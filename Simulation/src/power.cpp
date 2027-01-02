// Great families, guilds, the temple and outlaws. Each acts through its own people, spends its
// own money, and is judged by whatever the public happened to see.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string cap(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coin(float c) { return std::to_string(static_cast<int>(c + 0.5f)) + " coins"; }
}  // namespace

const char* plotName(Plot p) {
  static const char* const n[] = {"Nothing", "Help the poor", "Throw a feast", "Win someone over", "Buy the mayor", "Demand protection money", "Buy a business", "Spread a rumour", "Burn a rival's property", "Rob a cart", "Send a beating", "Have someone killed", "Make a pact", "Make peace", "Stop work for better pay", "Seize the High Hall", "Throw out the lord"};
  return n[clampi(static_cast<int>(p), 0, kPlots - 1)];
}
const char* powerKindName(PowerKind k) { static const char* const n[] = {"Great family", "Merchants' guild", "Workers' brotherhood", "Temple order", "Outlaws"}; return n[clampi(static_cast<int>(k), 0, 4)]; }
const char* rankName(PowerKind k, int rank) {
  static const char* const n[5][5] = {{"", "sworn to the family", "steward", "right hand", "head of the family"}, {"", "member", "factor", "treasurer", "guildmaster"}, {"", "member", "organiser", "second", "speaker"}, {"", "follower", "warden", "prior", "high keeper"}, {"", "runner", "lookout", "lieutenant", "chief"}};
  return n[clampi(static_cast<int>(k), 0, 4)][clampi(rank, 0, 4)];
}

// Everything a power can think or do. It borrows the region for the length of a call.
struct Intrigue {
  Region& r; Powers& w; Rng d{1};
  explicit Intrigue(Region& region) : r(region), w(*region.powers_) { d.s = w.dice; }
  ~Intrigue() { w.dice = d.s; }
  Intrigue(const Intrigue&) = delete;
  Intrigue& operator=(const Intrigue&) = delete;

  Town& T(int i) { return *r.towns_[ix(i)]; }
  Power& F(int i) { return w.list[ix(i)]; }
  int towns() const { return r.size(); }
  int powers() const { return static_cast<int>(w.list.size()); }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  bool counts(const Person& p) const { return p.alive && !p.player && ((p.inTown && !p.visitor) || p.away); }  // on record where they live
  int homeOf(int32_t soul) const { return soul == kPlayerSoul ? r.player_ : r.homeOf(soul); }
  Person* who(int32_t soul) { if (soul < 0) return nullptr; const int t = homeOf(soul); if (t < 0) return nullptr; const Id i = T(t).localOf(soul); return i < 0 ? nullptr : &T(t).P(i); }
  Id in(int town, int32_t soul) { const int h = homeOf(soul); if (h < 0) return None; if (h == town) return T(town).localOf(soul); return r.mirror(h, T(h).localOf(soul), town, 1); }
  std::string nameOf(int32_t soul) { if (soul < 0) return "nobody"; const int h = homeOf(soul); if (h < 0) return "nobody"; const Id i = T(h).localOf(soul); return i < 0 ? "nobody" : T(h).fullName(i); }
  float trait(int32_t soul, Trait t) { const Person* p = who(soul); return p ? p->trait[t] : 0; }
  std::string siteName(int i) const { return r.sites_[ix(i)].name; }
  float people(int t) { return static_cast<float>(T(t).stats().population); }

  // ---- records
  void note(int by, int town, int foe, const std::string& text, int weight, bool open) {
    Deedlog l; l.day = today(); l.by = static_cast<int16_t>(by); l.town = static_cast<int16_t>(town); l.foe = static_cast<int16_t>(foe); l.weight = static_cast<uint8_t>(weight); l.open = open; l.text = cap(text); w.log.push_back(l);
    if (w.log.size() > 500) w.log.erase(w.log.begin(), w.log.begin() + 100);
  }
  void chronicle(const std::string& text, int town, int house, int rival, int32_t soul, int weight) {
    History& h = *r.history_; Past p; p.id = static_cast<int32_t>(h.events.size()); p.kind = PastKind::Recent; p.year = static_cast<int16_t>(dateOf(r.now_).year); p.place = p.town = static_cast<int16_t>(town);
    p.house = static_cast<int16_t>(house); p.rival = static_cast<int16_t>(rival); p.weight = static_cast<uint8_t>(weight); p.soul = soul == kPlayerSoul ? -1 : soul; p.text = cap(text); if (house >= 0 && rival >= 0) p.cause = h.lastBetween(house, rival);
    h.events.push_back(p);
  }
  bool oldNews(int a, int b, bool truce) const {  // the chronicle does not need telling twice
    int same = 0; for (const Deedlog& l : w.log) same += ((l.by == a && l.foe == b) || (l.by == b && l.foe == a)) && today() - l.day < 700 && l.text.find(truce ? " made peace" : " made a pact") != std::string::npos; return same > 1;
  }
  void warm(int a, int b, float v) { if (a < 0 || b < 0 || a == b) return; for (int k = 0; k < 2; ++k) { float& s = F(k ? b : a).stance[ix(k ? a : b)]; s = clampf(s + v, -100, 100); } }
  int32_t event(int town, Ev k, Id a, Id b, Id place, float amount, int weight, int power) { Town& t = T(town); const int32_t e = t.happen(k, a, b, place, amount, weight); t.events_.back().power = static_cast<int16_t>(power); return e; }
  void tellSome(int town, int32_t e, Id blamed, int n) { Town& t = T(town); for (int k = 0; k < n * 4 && n > 0; ++k) { Person& p = t.people_[ix(d.below(static_cast<int>(t.people_.size())))]; if (!t.resident(p) || t.age(p) < 10) continue; t.learn(p, e, blamed, None, 0, 0.75f); --n; } }

  static void gathered(Town& c, int32_t e, Id place) { if (place >= 0) c.witness(e, place); }

  // ---- who belongs
  static float eager(const Power& f, const Town& t, const Person& p) {  // how naturally someone would join, before asking who asks
    const bool owner = p.business >= 0 && t.B(p.business).owner == p.id && !t.B(p.business).civic; const float purse = p.household >= 0 ? t.houseOf(p).coin : 0;
    switch (f.kind) {
      case PowerKind::House: return (p.house == f.house ? 62.0f : -12.0f) + p.trait[Ambition] * 14;
      case PowerKind::Guild: return (owner ? 44.0f : -30.0f) + p.trait[Ambition] * 18 + (purse > 500 ? 10.0f : 0.0f);
      case PowerKind::Hands: return (p.business >= 0 && !owner ? 16.0f : -30.0f) + p.trait[Courage] * 12 + p.trait[Kindness] * 10 + (purse < 120 ? 12.0f : 0.0f);
      case PowerKind::Temple: return p.faith * 0.22f + p.trait[Kindness] * 18 + p.trait[Honesty] * 14 - 8 + (p.business >= 0 && t.B(p.business).kind == BizKind::Temple ? 60.0f : 0.0f);
      default: return -p.trait[Honesty] * 28 + p.trait[Courage] * 10 + (p.joblessDays > 20 ? 14.0f : -8.0f) + (purse < 60 ? 12.0f : 0.0f) - (t.age(p) > 55 ? 20.0f : 0.0f) - (p.business >= 0 && t.B(p.business).kind == BizKind::Watch ? 60.0f : 0.0f);
    }
  }
  void swear(int f, int town, Person& p) { p.faction = static_cast<int16_t>(f); p.rank = Sworn; copy(town, p); }
  void copy(int town, const Person& p) { const int32_t s = p.soul; const int16_t f = p.faction; const uint8_t k = p.rank; for (int i = 0; i < towns(); ++i) if (i != town) { const Id q = T(i).localOf(s); if (q >= 0) { T(i).P(q).faction = f; T(i).P(q).rank = k; } } }
  void leave(int town, Person& p) { p.faction = -1; p.rank = RankNone; copy(town, p); }

  float presence(int town, const Person& p) {  // what makes others follow
    const Town& t = T(town); float s = p.trait[Ambition] * 14 + p.trait[Courage] * 6 + p.trait[Sociability] * 5 + p.rank * 6; const int a = t.age(p); s += static_cast<float>(std::min(a, 55)) * 0.35f - (a > 70 ? 15.0f : 0.0f);
    if (p.business >= 0 && t.B(p.business).owner == p.id) s += 9;
    if (t.mayor_ == p.id) s += 12;
    return s - (p.jailUntilDay > t.today() ? 40.0f : 0.0f);
  }

  // Starts a power, or a new one in the place of one that fell.
  bool rise(int f, PowerKind kind, int16_t year) {
    Power n; n.kind = kind; n.since = year; n.hold.assign(ix(towns()), 0); n.stance.assign(w.list.size(), 0); n.coin = 500; n.last.assign(ix(kPlots), today() - 200);
    if (!F(f).stance.empty()) n.stance = F(f).stance;
    const History& h = *r.history_; auto taken = [&](const std::string& s) { for (const Power& o : w.list) if (o.name == s) return true; return false; };
    if (kind == PowerKind::House) {
      std::vector<float> score(ix(kHouses), 0); std::vector<int> count(ix(kHouses), 0);
      for (int t = 0; t < towns(); ++t) for (const Person& p : T(t).people_) if (counts(p) && p.house >= 0 && p.house < kHouses && T(t).age(p) >= 18) { ++count[ix(p.house)]; score[ix(p.house)] += 1.0f + (p.business >= 0 && T(t).B(p.business).owner == p.id ? 2.5f : 0.0f); }
      int best = -1; float top = 0; for (int i = 0; i < kHouses; ++i) { bool used = count[ix(i)] < 8; for (const Power& o : w.list) used = used || (o.standing && o.house == i); if (used) continue; const float s = score[ix(i)] + h.houses[ix(i)].standing * 1.6f + (h.houses[ix(i)].ruled ? 8.0f : 0.0f); if (s > top) { top = s; best = i; } }
      if (best < 0) return false;
      n.house = static_cast<int16_t>(best); n.name = "House " + h.houses[ix(best)].name; if (year == h.to) n.since = std::max<int16_t>(h.houses[ix(best)].since, static_cast<int16_t>(h.from)); n.coin = 900;
    } else {
      const char* const* pool = kind == PowerKind::Guild ? lore::kGuild : kind == PowerKind::Hands ? lore::kHand : kind == PowerKind::Temple ? lore::kOrder : lore::kGang; const int size = kind == PowerKind::Outlaw ? 4 : 3; const int start = kind == PowerKind::Temple && d.chance(0.45f) ? 0 : d.below(size);  // the Lamplighters run most town temples
      n.name = pool[start]; for (int k = 0; k < size && taken(n.name); ++k) n.name = pool[(start + k) % size];
      if (year == h.to) n.since = static_cast<int16_t>(year - (kind == PowerKind::Temple ? 120 : kind == PowerKind::Outlaw ? 6 : 35) - d.below(kind == PowerKind::Outlaw ? 10 : 60));
      if (kind == PowerKind::Outlaw) { std::vector<int> lairs; for (size_t i = 0; i < h.marks.size(); ++i) if (h.marks[i].kind != MarkKind::Battlefield && h.marks[i].kind != MarkKind::Shrine) lairs.push_back(static_cast<int>(i)); if (lairs.empty()) for (size_t i = 0; i < h.marks.size(); ++i) lairs.push_back(static_cast<int>(i)); if (!lairs.empty()) n.mark = static_cast<int16_t>(lairs[ix(d.below(static_cast<int>(lairs.size())))]); n.coin = 150; }
    }
    F(f) = std::move(n); Power& q = F(f); int joined = 0;
    const float bar = kind == PowerKind::House ? 34.0f : kind == PowerKind::Guild ? 40.0f : kind == PowerKind::Hands ? 30.0f : kind == PowerKind::Temple ? 36.0f : 30.0f, share = kind == PowerKind::House ? 0.9f : kind == PowerKind::Guild ? 0.36f : 0.45f;
    for (int t = 0; t < towns(); ++t) for (Person& p : T(t).people_) if (counts(p) && p.faction < 0 && T(t).age(p) >= 18 && T(t).age(p) < 76) { const float e = eager(q, T(t), p); if (e > bar && d.chance(share)) { swear(f, t, p); ++joined; } }
    if (joined < 5) for (int k = 0; k < 3000 && joined < 8; ++k) { const int t = d.below(towns()); Person& p = T(t).people_[ix(d.below(static_cast<int>(T(t).people_.size())))]; if (counts(p) && p.faction < 0 && T(t).age(p) >= 18 && T(t).age(p) < 60 && eager(q, T(t), p) > 8) { swear(f, t, p); ++joined; } }
    for (int b = 0; b < powers(); ++b) if (b != f && !F(b).name.empty()) { const float v = clampf(nature(f, b) + d.bell() * 12, -90, 80); F(f).stance[ix(b)] = v; F(b).stance[ix(f)] = v; }
    for (auto& t : r.towns_) t->view_[ix(f)] = kind == PowerKind::Temple ? 25.0f : kind == PowerKind::Outlaw ? -30.0f : 0.0f;
    return true;
  }
  float nature(int a, int b) {  // where two powers drift to if nothing happens
    const PowerKind x = std::min(F(a).kind, F(b).kind), y = std::max(F(a).kind, F(b).kind);
    if (x == PowerKind::House && y == PowerKind::House) return 14 - r.history_->grudge(F(a).house, F(b).house) * 1.1f;
    if (y == PowerKind::Outlaw) return x == PowerKind::Guild ? -58.0f : x == PowerKind::Temple ? -38.0f : x == PowerKind::Hands ? -12.0f : -26.0f;
    if (x == PowerKind::Guild && y == PowerKind::Hands) return -36;
    if (x == PowerKind::House && y == PowerKind::Hands) return -12;
    if (x == PowerKind::House && y == PowerKind::Guild) return 6;
    return y == PowerKind::Temple ? 16.0f : 0.0f;
  }

  // Head counts, captains, and what happens when a leader is gone.
  void census() {
    const size_t n = w.list.size(); std::vector<int> all(n, 0); struct Best { float s = -1e9f; int32_t soul = -1; int town = -1; }; std::vector<Best> cap_(n * ix(towns())), top(n), heir(n); std::vector<int> here(n * ix(towns()), 0);
    for (int t = 0; t < towns(); ++t) for (Person& p : T(t).people_) {
      if (!counts(p) || p.faction < 0) continue;
      const size_t f = ix(p.faction), k = f * ix(towns()) + ix(t); ++all[f]; ++here[k]; const float s = presence(t, p); if (p.soul == w.list[f].lead) continue;
      if (s > cap_[k].s) cap_[k] = {s, p.soul, t};
      if (s > top[f].s) top[f] = {s, p.soul, t};
      if (w.list[f].kind == PowerKind::House && p.house == w.list[f].house) { const float e = s + static_cast<float>(T(t).age(p)) * 0.3f; if (e > heir[f].s) heir[f] = {e, p.soul, t}; }
    }
    for (size_t f = 0; f < n; ++f) {
      Power& q = w.list[f]; q.members = all[f] + (w.mine == static_cast<int>(f) ? 1 : 0); if (!q.standing) continue;
      if (all[f] < 3) { fall(static_cast<int>(f)); continue; }
      const Person* l = who(q.lead); const bool gone = q.lead < 0 || !l || !l->alive || l->faction != static_cast<int>(f) || (!l->player && !counts(*l));
      if (gone) {
        const Best& b = heir[f].soul >= 0 ? heir[f] : top[f]; const int32_t old = q.lead; const bool first = old < 0; q.lead = b.soul; q.seat = static_cast<int16_t>(b.town);
        if (!first) { note(static_cast<int>(f), b.town, -1, nameOf(b.soul) + " now leads " + q.name, 2, q.kind != PowerKind::Outlaw); if (q.kind != PowerKind::Outlaw) chronicle(nameOf(b.soul) + " became the head of " + q.name, b.town, q.house, -1, b.soul, 1); }
        if (w.crown == static_cast<int>(f)) w.lord = b.soul;
      } else if (!l->player) q.seat = static_cast<int16_t>(homeOf(q.lead));
    }
    for (int t = 0; t < towns(); ++t) for (Person& p : T(t).people_) {
      if (!counts(p) || p.faction < 0) continue;
      const size_t f = ix(p.faction), k = f * ix(towns()) + ix(t); const uint8_t want = p.soul == w.list[f].lead ? Leader : p.soul == cap_[k].soul && here[k] >= 3 ? Captain : Sworn;
      if (p.rank != want) { p.rank = want; copy(t, p); }
    }
  }
  void fall(int f) {
    Power& q = F(f); q.standing = false; q.fellDay = today(); q.lead = -1; for (float& h : q.hold) h = 0;
    if (q.kind != PowerKind::Outlaw) chronicle(cap(q.name) + " came to an end", q.seat, q.house, -1, -1, 2);
    note(f, q.seat, -1, q.name + " came to an end", 2, true);
    for (int t = 0; t < towns(); ++t) for (Person& p : T(t).people_) if (p.faction == f) { p.faction = -1; p.rank = RankNone; }
    w.schemes.erase(std::remove_if(w.schemes.begin(), w.schemes.end(), [&](const Scheme& s) { return s.by == f || s.foe == f; }), w.schemes.end());
    w.rackets.erase(std::remove_if(w.rackets.begin(), w.rackets.end(), [&](const Racket& k) { return k.by == f; }), w.rackets.end());
    for (int16_t& p : w.pocket) if (p == f) p = -1;
    if (w.crown == f) { w.crown = -1; w.lord = -1; }
    if (w.mine == f) { w.mine = -1; w.rank = 0; w.favour = 0; w.task = {}; }
  }

  // ---- grip and money, once a week
  void grip() {
    const size_t n = w.list.size();
    for (int t = 0; t < towns(); ++t) {
      Town& c = T(t); const float pop = std::max(20.0f, people(t)); std::vector<float> raw(n, 0);
      for (const Person& p : c.people_) if (counts(p) && p.faction >= 0) raw[ix(p.faction)] += (F(p.faction).kind == PowerKind::House ? 1.7f : 1.0f) + (p.rank >= Captain ? 1.5f : 0.0f) + (p.business >= 0 && c.B(p.business).owner == p.id && !c.B(p.business).civic ? 1.3f : 0.0f) + (c.mayor_ == p.id ? pop * 0.035f : 0.0f);
      float sum = pop * 0.085f; for (size_t f = 0; f < n; ++f) { if (!w.list[f].standing) { raw[f] = 0; continue; } if (raw[f] > 0) raw[f] += std::max(0.0f, c.view_[f]) * pop * 0.0007f; if (w.pocket[ix(t)] == static_cast<int>(f)) raw[f] += pop * 0.03f; if (w.crown == static_cast<int>(f)) raw[f] += pop * (t == 0 ? 0.06f : 0.02f); raw[f] *= 1 + std::min(0.0f, c.view_[f]) * 0.005f; }
      for (const Racket& k : w.rackets) if (k.town == t) raw[ix(k.by)] += 1.5f;
      for (float v : raw) sum += v;
      int best = -1, second = -1; for (size_t f = 0; f < n; ++f) { float& h = w.list[f].hold[ix(t)]; h += (raw[f] / sum * 100 - h) * 0.3f; const int i = static_cast<int>(f); if (best < 0 || h > F(best).hold[ix(t)]) { second = best; best = i; } else if (second < 0 || h > F(second).hold[ix(t)]) second = i; }
      int16_t& now = w.ruler[ix(t)]; if (best < 0) continue;
      const float h = F(best).hold[ix(t)];
      if (best != now && h > 20 && (now < 0 || h > F(now).hold[ix(t)] + 4)) {
        const int was = now; now = static_cast<int16_t>(best); note(best, t, was, F(best).name + " became the strongest voice in " + siteName(t) + (was >= 0 ? ", and " + F(was).name + " lost it" : std::string()), 2, true); if (was >= 0) { warm(best, was, -10); if (T(t).kind() != SiteKind::Village) chronicle(F(best).name + " took " + siteName(t) + " from " + F(was).name, t, F(best).house, F(was).house, F(best).lead, 2); }
      } else if (now >= 0 && F(now).hold[ix(t)] < 14) now = -1;
      if (best >= 0 && second >= 0 && F(second).hold[ix(t)] > 18) warm(best, second, -0.5f);  // two of them cannot both have it
    }
  }
  void purses() {
    for (int t = 0; t < towns(); ++t) {
      Town& c = T(t); const float pop = people(t); if (w.pocket[ix(t)] >= 0 && (c.mayor_ < 0 || c.P(c.mayor_).soul != w.pocketed[ix(t)])) w.pocket[ix(t)] = -1;
      const int f = w.ruler[ix(t)];
      if (f >= 0 && F(f).kind != PowerKind::Outlaw) { const float kind = trait(F(f).lead, Kindness), rate = 0.006f * (1.2f - kind * 0.7f), v = std::min(std::max(0.0f, c.treasury_ - 300) * rate, pop * 0.06f); c.treasury_ -= v; F(f).coin += v; float& o = c.view_[ix(f)]; o = clampf(o + kind * 0.5f - 0.1f, -100, 100); }
      if (const int k = w.pocket[ix(t)]; k >= 0) { const float v = std::min(std::max(0.0f, c.treasury_ - 300) * 0.006f, pop * 0.06f); c.treasury_ -= v; F(k).coin += v; }
      if (w.crown >= 0) { const float v = std::min(std::max(0.0f, c.treasury_ - 300) * 0.005f, pop * 0.05f); c.treasury_ -= v; F(w.crown).coin += v; }
      for (float& o : c.view_) o *= 0.985f;
    }
    for (size_t i = 0; i < w.rackets.size();) {
      const Racket k = w.rackets[i]; Business& b = T(k.town).B(k.business); const bool ends = !b.open || b.owner < 0 || T(k.town).P(b.owner).faction == k.by || F(k.by).hold[ix(k.town)] < 2 || d.chance(0.03f);
      if (ends) { w.rackets.erase(w.rackets.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
      const float v = clampf(b.coin * 0.05f, 0, 14); b.coin -= v; F(k.by).coin += v; ++i;
    }
    // Dues in from those who have plenty, help out to those who have little.
    for (int t = 0; t < towns(); ++t) for (Person& p : T(t).people_) {
      if (!counts(p) || p.faction < 0 || p.household < 0) continue;
      Household& h = T(t).houseOf(p); Power& f = F(p.faction); if (h.coin > 250) { const float v = std::min(6.0f, h.coin * 0.008f); h.coin -= v; f.coin += v; } else if (h.coin < 50 && f.coin > 120) { h.coin += 5; f.coin -= 5; }
      if (p.rank >= Captain && f.coin > 300) { h.coin += 4; f.coin -= 4; }
    }
    for (Power& f : w.list) { f.heat *= 0.93f; if (f.standing && f.coin > 2200) { const float v = (f.coin - 2200) * 0.15f; f.coin -= v; Town& c = T(f.seat); c.treasury_ += v; float& o = c.view_[static_cast<size_t>(&f - w.list.data())]; o = clampf(o + 1.5f, -100, 100); } }  // walls, wells and a new roof for the school
  }

  // ---- choosing what to do
  int32_t agentIn(int f, int town, bool rough) {  // the best member for the job, in that town if there is one
    int32_t best = -1; float top = -1e9f;
    for (const Person& p : T(town).people_) { if (!counts(p) || p.away || p.faction != f || p.jailUntilDay > today() || p.illness > 0.4f || T(town).age(p) > 72) continue; const float s = (rough ? p.trait[Courage] * 20 - p.trait[Kindness] * 14 - p.trait[Honesty] * 6 : p.trait[Sociability] * 12 + p.trait[Kindness] * 6 + p.rank * 8) + d.unit() * 14 - (rough && p.rank == Leader ? 40.0f : 0.0f); if (s > top) { top = s; best = p.soul; } }
    return best;
  }
  bool active(int f) const { for (const Scheme& s : w.schemes) if (s.by == f && !s.ordered) return true; return false; }
  float cost(Plot p, int town) { const float pop = people(town); switch (p) { case Plot::Alms: return 40 + pop * 0.22f; case Plot::Feast: return 60 + pop * 0.3f; case Plot::Bribe: return 90 + pop * 0.2f; case Plot::Buyout: return 420; case Plot::Burn: return 40; case Plot::Beating: return 25; case Plot::Murder: return 180; case Plot::Pact: case Plot::Truce: return 60; case Plot::Seize: case Plot::Topple: return 600; default: return 0; } }

  Id someBusiness(int f, int town, int foe, bool poor) {  // whose owner is not one of ours; a foe's if one is named
    Town& t = T(town); Id best = None; float top = -1e9f;
    for (const Business& b : t.businesses_) {
      if (!b.open || b.civic || b.owner < 0 || !t.resident(t.P(b.owner)) || t.P(b.owner).faction == f || (foe >= 0 && t.P(b.owner).faction != foe)) continue;
      bool held = false; for (const Racket& k : w.rackets) held = held || (k.town == town && k.business == b.id && k.by == f);
      if (held) continue;
      const float s = (poor ? -b.coin : b.coin) * 0.05f + d.unit() * 20; if (s > top) { top = s; best = b.id; }
    }
    return best;
  }
  int32_t foeIn(int foe, int town) { int32_t best = -1; float top = -1e9f; for (const Person& p : T(town).people_) if (counts(p) && !p.away && p.faction == foe && T(town).age(p) >= 18 && p.jailUntilDay <= today()) { const float s = p.rank * 6 + d.unit() * 12; if (s > top) { top = s; best = p.soul; } } return best; }

  // Fills in who and whom. False when it cannot be done.
  bool plan(Scheme& s) {
    const int f = s.by, t = s.town; Town& c = T(t); const bool rough = s.plot == Plot::Racket || s.plot == Plot::Burn || s.plot == Plot::Raid || s.plot == Plot::Beating || s.plot == Plot::Murder || s.plot == Plot::Seize;
    s.agent = agentIn(f, t, rough); if (s.agent < 0) return false;
    switch (s.plot) {
      case Plot::Bribe: if (c.mayor_ < 0 || c.P(c.mayor_).faction == f || c.P(c.mayor_).player || w.pocket[ix(t)] == f || (w.pocket[ix(t)] >= 0 && !s.ordered && d.chance(0.8f))) return false; s.target = c.P(c.mayor_).soul; s.foe = c.P(c.mayor_).faction; return true;
      case Plot::Racket: { if (F(f).hold[ix(t)] < 4) return false; const Id b = someBusiness(f, t, s.foe, false); if (b < 0) return false; s.place = b; s.target = c.P(c.B(b).owner).soul; s.foe = c.P(c.B(b).owner).faction; return true; }
      case Plot::Buyout: { const Id b = someBusiness(f, t, -1, true); if (b < 0) return false; const int o = c.P(c.B(b).owner).faction; if (o >= 0 && w.stance(f, o) < -20) return false; s.place = b; s.target = c.P(c.B(b).owner).soul; s.foe = static_cast<int16_t>(o); return true; }
      case Plot::Burn: { const Id b = someBusiness(f, t, s.foe, false); if (b < 0) return false; s.place = c.B(b).place; s.target = c.P(c.B(b).owner).soul; return true; }
      case Plot::Strike: { Id best = None; float top = 220; for (const Business& b : c.businesses_) if (b.open && !b.civic && b.owner >= 0 && b.staff.size() >= 2 && c.P(b.owner).faction != f && b.coin > top && !c.P(b.owner).player) { top = b.coin; best = b.id; } if (best < 0) return false; s.place = best; s.target = c.P(c.B(best).owner).soul; s.foe = c.P(c.B(best).owner).faction; return true; }
      case Plot::Slander: case Plot::Beating: case Plot::Murder: if (s.foe < 0) return false; s.target = foeIn(s.foe, t); return s.target >= 0;
      case Plot::Pact: case Plot::Truce: return s.foe >= 0 && F(s.foe).standing;
      case Plot::Raid: return !carts().empty();
      case Plot::Seize: s.foe = w.crown; return t == 0 && w.crown != f;
      case Plot::Topple: s.foe = w.crown; return w.crown >= 0 && w.crown != f && t == 0;
      default: return true;
    }
  }
  std::vector<size_t> carts() { std::vector<size_t> v; for (size_t i = 0; i < r.journeys_.size(); ++i) { const Journey& j = r.journeys_[i]; if (j.errand == Errand::Trade && (j.stage == Stage::Out || j.stage == Stage::Back) && !j.cargo.empty() && j.robbed < 0) v.push_back(i); } return v; }

  void scheme(int f) {
    Power& q = F(f); if (!q.standing || q.lead < 0 || q.lead == kPlayerSoul || active(f)) return;
    const float kind = trait(q.lead, Kindness), honest = trait(q.lead, Honesty), bold = trait(q.lead, Courage), hungry = trait(q.lead, Ambition); const bool bandit = q.kind == PowerKind::Outlaw;
    struct Idea { float s; Scheme it; }; std::vector<Idea> l;
    auto add = [&](Plot p, float s, int town, int foe) { if (town < 0 || q.coin < cost(p, town) * 1.15f) return; Scheme x; x.plot = p; x.by = static_cast<int16_t>(f); x.town = static_cast<int16_t>(town); x.foe = static_cast<int16_t>(foe); const int32_t since = today() - q.last[ix(static_cast<int>(p))]; const float again = since >= 70 ? 0.0f : 0.9f * static_cast<float>(70 - since) / 70, luck = d.unit() * 0.9f; l.push_back({s + luck - again * (p == Plot::Recruit ? 0.6f : 1.0f), x}); };
    std::vector<int> mine; int thin = -1, contested = -1; float a = 1e9f, b = 1e9f;
    for (int t = 0; t < towns(); ++t) { bool any = false; for (const Person& p : T(t).people_) if (counts(p) && !p.away && p.faction == f) { any = true; break; } if (!any) continue; mine.push_back(t); const float o = T(t).view_[ix(f)] + d.unit() * 25; if (o < a) { a = o; thin = t; } const int u = w.ruler[ix(t)]; const float gap = (u == f || u < 0 ? 12.0f : F(u).hold[ix(t)] - q.hold[ix(t)]) - (t == 0 ? 6.0f : 0.0f) + d.unit() * 10; if (gap < b) { b = gap; contested = t; } }
    if (mine.empty()) return;
    const int any = mine[ix(d.below(static_cast<int>(mine.size())))]; int foe = -1, friendly = -1; float worst = -22, best = 18;
    for (int o = 0; o < powers(); ++o) if (o != f && F(o).standing) { const float s = w.stance(f, o) + d.unit() * 10; if (s < worst) { worst = s; foe = o; } if (s > best && w.stance(f, o) < 45) { best = s; friendly = o; } }
    int front = -1; if (foe >= 0) for (int t : mine) if (foeIn(foe, t) >= 0 && (front < 0 || d.chance(0.5f))) front = t;
    const float hate = foe >= 0 ? std::min(1.0f, -w.stance(f, foe) / 100) : 0;
    add(Plot::Recruit, 0.65f + (q.members < 20 ? 0.4f : 0.0f), contested, -1);
    if (!bandit) { add(Plot::Alms, 0.25f + kind * 0.6f + (q.kind == PowerKind::Temple ? 0.7f : 0.0f), thin, -1); add(Plot::Feast, 0.2f + (q.kind == PowerKind::House ? 0.35f : 0.0f) + kind * 0.2f, contested, -1); }
    add(Plot::Bribe, 0.15f - honest * 0.6f + hungry * 0.45f - (q.kind == PowerKind::Temple ? 0.5f : 0.0f), contested, -1);
    add(Plot::Racket, bandit ? 0.75f : -0.1f - kind * 0.6f - honest * 0.45f - (q.kind == PowerKind::Temple || q.kind == PowerKind::Hands ? 0.6f : 0.0f), any, foe >= 0 && d.chance(0.4f) ? foe : -1);
    if (q.kind == PowerKind::Guild || q.kind == PowerKind::House) add(Plot::Buyout, (q.kind == PowerKind::Guild ? 0.7f : 0.25f) + hungry * 0.3f, any, -1);
    if (q.kind == PowerKind::Hands) add(Plot::Strike, 0.75f + bold * 0.4f, any, -1);
    if (bandit) add(Plot::Raid, 1.0f + bold * 0.2f, any, -1);
    if (foe >= 0 && front >= 0) {
      add(Plot::Slander, 0.2f + hate * 0.6f - honest * 0.5f, front, foe);
      add(Plot::Beating, hate * 0.9f - kind * 0.6f - 0.1f + (bandit ? 0.15f : 0.0f), front, foe);
      if (hate > 0.45f && today() - w.lastFire > 150) add(Plot::Burn, hate * 0.7f - kind * 0.8f - 0.25f, front, foe);
      if (hate > 0.6f && kind < -0.15f && today() - w.lastKilling > 220) add(Plot::Murder, hate - kind * 0.8f - 0.55f, front, foe);
    }
    if (foe >= 0 && hate > 0.5f && F(foe).lead != kPlayerSoul) add(Plot::Truce, kind * 0.7f - 0.05f - bold * 0.2f, q.seat, foe);
    if (friendly >= 0 && F(friendly).lead != kPlayerSoul) add(Plot::Pact, 0.3f + hungry * 0.1f, q.seat, friendly);
    if (w.crown != f && !bandit && today() - w.crownDay > 200 && (w.crown < 0 ? hungry > 0.1f && q.kind != PowerKind::Hands && q.kind != PowerKind::Temple && q.hold[0] > 15 && w.ruler[0] == f : false)) add(Plot::Seize, 0.2f + hungry * 0.7f - honest * 0.2f, 0, -1);
    if (w.crown >= 0 && w.crown != f && !bandit && today() - w.crownDay > 120 && q.hold[0] > 7 && (T(0).view_[ix(w.crown)] < -14 || w.stance(f, w.crown) < -45)) add(Plot::Topple, 0.55f + bold * 0.6f, 0, w.crown);
    std::sort(l.begin(), l.end(), [](const Idea& x, const Idea& y) { return x.s != y.s ? x.s > y.s : x.it.plot < y.it.plot; });
    for (Idea& i : l) { if (i.s < 0.62f) break; if (!plan(i.it)) continue;
 launch(i.it, 3 + d.below(6)); return; }
  }
  void launch(Scheme& s, int days) { s.id = w.nextScheme++; s.due = today() + days; F(s.by).coin -= cost(s.plot, s.town); w.schemes.push_back(s); F(s.by).last[ix(static_cast<int>(s.plot))] = today(); }

  // ---- doing it
  bool seen(float risk, const Scheme& s) { return d.chance(risk * (s.betrayed ? 2.5f : 1.0f)); }
  void grievance(int f, int foe, float v, const Scheme& s) { warm(f, foe, v); if (s.ordered || w.mine == f) regard(foe, v * 0.25f); }
  void regard(int f, float v) { if (f >= 0) { float& x = w.regard[ix(f)]; x = clampf(x + v, -100, 100); } }
  void feud(int f, int foe, float v) { if (foe >= 0 && F(f).house >= 0 && F(foe).house >= 0) r.history_->setGrudge(F(f).house, F(foe).house, r.history_->grudge(F(f).house, F(foe).house) + v); }

  void carry(Scheme s) {
    const int f = s.by, t = s.town; if (!F(f).standing) return;
    Town& c = T(t); const Person* ag = who(s.agent); if (!ag || !ag->alive || ag->faction != f || ag->jailUntilDay > today()) { s.agent = agentIn(f, t, true); if (s.agent < 0) return; }
    const Id me = in(t, s.agent), them = s.target >= 0 ? in(t, s.target) : None; if (me < 0 || (s.target >= 0 && (them < 0 || !c.P(them).alive))) return;
    const float spent = cost(s.plot, t); const std::string us = F(f).name, site = siteName(t), a = nameOf(s.agent), b = s.target >= 0 ? nameOf(s.target) : ""; const Id square = c.findPlace(PlaceKind::Square, None); const std::string foe = s.foe >= 0 ? F(s.foe).name : "";
    const bool foiled = s.betrayed && d.chance(0.75f);
    if (foiled && s.plot != Plot::Alms && s.plot != Plot::Feast && s.plot != Plot::Recruit) {
      note(f, t, s.foe, "somebody talked. " + a + " was expected in " + site + ", and " + std::string(plotName(s.plot)) + " came to nothing", 2, true); const int32_t e = event(t, Ev::Threat, me, them, c.findPlace(PlaceKind::Watch, None), 0, 2, f); tellSome(t, e, me, 8); if (s.foe >= 0) grievance(f, s.foe, -14, s);
      Person& p = c.P(me); if (c.resident(p) && !p.player && d.chance(0.6f)) c.arrest(p, e);
      return;
    }
    switch (s.plot) {
      case Plot::Alms: {
        const int32_t e = event(t, Ev::Alms, me, None, square, spent, 2, f); std::vector<Id> poor; for (const Household& h : c.households_) if (!h.members.empty() && !h.guest && h.coin < 90) poor.push_back(h.id);
        std::sort(poor.begin(), poor.end(), [&](Id x, Id y) { const float m = c.households_[ix(x)].coin, n = c.households_[ix(y)].coin; return m != n ? m < n : x < y; }); if (poor.size() > 14) poor.resize(14);
        if (poor.empty()) c.treasury_ += spent;
        for (Id h : poor) { c.households_[ix(h)].coin += spent / static_cast<float>(poor.size()); for (Id p : std::vector<Id>(c.households_[ix(h)].members)) if (c.P(p).inTown) { c.learn(c.P(p), e, me, None, 0, 1); c.P(p).mood = clampf(c.P(p).mood + 6, -100, 100); } }
        gathered(c, e, square); tellSome(t, e, me, 6); note(f, t, -1, us + " gave " + coin(spent) + " to the poor of " + site, 1, true); break; }
      case Plot::Feast: {
        Id inn = c.findPlace(PlaceKind::Tavern, square); if (inn < 0) inn = square; const int32_t e = event(t, Ev::Feast, me, None, inn, spent, 2, f); if (c.L(inn).business >= 0) { Business& tav = c.B(c.L(inn).business); tav.coin += spent; tav.soldToday += spent; }
        gathered(c, e, inn); for (Id p : std::vector<Id>(c.L(inn).occupants)) c.P(p).joy = clampf(c.P(p).joy + 15, 0, 100);
        tellSome(t, e, me, static_cast<int>(people(t) * 0.12f)); note(f, t, -1, us + " paid for a feast in " + site, 1, true); break; }
      case Plot::Recruit: {
        Id best = None; float top = 30; for (const Person& p : c.people_) { if (!c.resident(p) || p.faction >= 0 || c.age(p) < 18 || c.age(p) > 70) continue; const Rel* k = c.findRel(p.id, me); const float v = eager(F(f), c, p) + (k ? k->affection * 0.4f + k->trust * 0.15f : -6.0f) + c.view_[ix(f)] * 0.35f + d.unit() * 12; if (v > top) { top = v; best = p.id; } }
        if (best < 0) { if (s.ordered) note(f, t, -1, a + " asked around " + site + " and nobody would join", 1, false); break; }
        swear(f, t, c.P(best)); Rel& k = c.rel(best, me); k.trust = clampf(k.trust + 10, -100, 100); k.affection = clampf(k.affection + 6, -100, 100);
        if (F(f).kind != PowerKind::Outlaw) { const int32_t e = event(t, Ev::Joined, best, None, c.P(best).act.place, 0, 0, f); c.noteLife(best, e); }
        note(f, t, -1, a + " brought " + c.fullName(best) + " of " + site + " into " + us, 1, F(f).kind != PowerKind::Outlaw); break; }
      case Plot::Bribe: {
        if (c.mayor_ != them) break;
        const float yes = 0.5f - c.P(them).trait[Honesty] * 0.5f + (c.houseOf(c.P(them)).coin < 200 ? 0.15f : 0.0f) + (c.P(them).faction >= 0 ? -0.15f : 0.0f); const Id hall = c.findPlace(PlaceKind::Hall, None);
        if (d.chance(yes)) { c.houseOf(c.P(them)).coin += spent; w.pocket[ix(t)] = static_cast<int16_t>(f); w.pocketed[ix(t)] = c.P(them).soul; const bool out = seen(0.2f, s); note(f, t, s.foe, b + " took " + coin(spent) + " from " + us + ", and " + site + " will go easy on them", 2, out); if (out) { const int32_t e = event(t, Ev::Bribed, me, them, hall, spent, 2, f); gathered(c, e, hall); tellSome(t, e, me, 10); } }
        else { F(f).coin += spent; const int32_t e = event(t, Ev::Bribed, me, them, hall, 0, 2, f); gathered(c, e, hall); tellSome(t, e, me, 8); note(f, t, s.foe, a + " tried to buy " + b + " in " + site + " and was shown the door", 1, true); }
        break; }
      case Plot::Racket: {
        Business& shop = c.B(s.place); if (!shop.open || shop.owner != them) break;
        const int32_t e = event(t, Ev::Extorted, me, them, shop.place, 0, 1, f); if (seen(0.5f, s)) gathered(c, e, shop.place); Rel& k = c.rel(them, me); k.fear = clampf(k.fear + 25, 0, 100); if (s.foe >= 0) grievance(f, s.foe, -9, s);
        if (c.P(them).trait[Courage] > 0.25f && d.chance(0.65f)) { note(f, t, s.foe, b + " refused to pay " + us + " at " + shop.name, 1, false); if (today() - w.lastFire > 150 && d.chance(0.25f)) { Scheme n; n.plot = Plot::Burn; n.by = s.by; n.town = s.town; n.foe = s.foe; n.agent = s.agent; n.target = s.target; n.place = shop.place; launch(n, 5 + d.below(6)); } }
        else { w.rackets.push_back({s.by, s.town, s.place}); note(f, t, s.foe, shop.name + " in " + site + " now pays " + us + " every week", 1, false); }
        break; }
      case Plot::Buyout: {
        Business& shop = c.B(s.place); if (!shop.open || shop.owner != them || !c.resident(c.P(them))) break;
        const float price = 260 + std::max(0.0f, shop.coin) * 0.5f; const Household& oh = c.houseOf(c.P(them)); if (price > F(f).coin + spent || (oh.coin > 900 && shop.coin > 250 && d.chance(0.7f))) { F(f).coin += spent; note(f, t, s.foe, b + " would not sell " + shop.name + " to " + us, 1, false); break; }
        Id boss = None; float top = -1e9f; for (const Person& p : c.people_) { if (!c.resident(p) || p.faction != f || c.age(p) < 21 || c.age(p) > 62) continue; bool owns = false; for (const Business& o : c.businesses_) owns = owns || o.owner == p.id; if (owns) continue; const float v = p.skill[static_cast<int>(shop.kind)] + p.trait[Ambition] * 20 + d.unit() * 10; if (v > top) { top = v; boss = p.id; } }
        if (boss < 0) { F(f).coin += spent; break; }
        const std::string sign = shop.name; F(f).coin += spent - price; c.houseOf(c.P(them)).coin += price; if (c.P(boss).business != shop.id) { if (c.P(boss).business >= 0) c.leaveJob(boss, Ev::Quit); c.hire(boss, shop.id); } shop.owner = boss;
        const int32_t e = event(t, Ev::Bought, boss, them, shop.place, price, 2, f); gathered(c, e, shop.place); c.noteLife(them, e); c.noteLife(boss, e); note(f, t, s.foe, us + " bought " + sign + " in " + site + ", and put " + c.fullName(boss) + " in charge", 1, true);
        c.events_.back().tale = c.describe(c.events_.back()); if (shop.kind != BizKind::Tavern && shop.kind != BizKind::Mine) { shop.name = c.P(boss).family + "'s " + placeKindName(shop.kind); c.L(shop.place).name = shop.name; } break; }
      case Plot::Slander: {
        const int32_t e = event(t, Ev::Rumour, None, them, c.P(me).act.place, 0, 1, -1); tellSome(t, e, them, 5 + static_cast<int>(people(t) * 0.02f)); float& v = c.view_[ix(s.foe)]; v = clampf(v - 6, -100, 100); note(f, t, s.foe, a + " started a rumour about " + b + " of " + foe + " in " + site, 1, false);
        if (seen(0.15f, s)) grievance(f, s.foe, -12, s);
        break; }
      case Plot::Burn: {
        w.lastFire = today(); const bool out = seen(0.4f, s); const std::string shop = c.L(s.place).name; const int32_t e = c.nextEvent_; c.ignite(s.place, out ? me : None); if (c.nextEvent_ == e) break;
        if (out) { for (Event& x : c.events_) if (x.id == e) x.power = static_cast<int16_t>(f); tellSome(t, e, me, 10); if (s.foe >= 0) { grievance(f, s.foe, -30, s); feud(f, s.foe, 20); } c.view_[ix(f)] = clampf(c.view_[ix(f)] - 10, -100, 100); } else if (s.foe >= 0) grievance(f, s.foe, -8, s);
        note(f, t, s.foe, a + " set fire to " + shop + " in " + site + " for " + us, 2, out); if (out) chronicle(us + " burned " + shop + " in " + site, t, F(f).house, s.foe >= 0 ? F(s.foe).house : -1, s.agent, 2); break; }
      case Plot::Raid: {
        std::vector<size_t> v = carts(); if (v.empty()) break;
        Journey& j = r.journeys_[v[ix(d.below(static_cast<int>(v.size())))]]; float loot = 0; for (Lot& l : j.cargo) { const float q = l.qty * 0.55f; l.qty -= q; loot += q * goodInfo(l.good).base * 0.5f; }
        loot = std::min(loot, 420.0f); j.robbed = static_cast<int16_t>(f); F(f).coin += loot; F(f).heat = std::min(100.0f, F(f).heat + 14); if (const int o = T(j.from).P(j.party[0]).faction; o >= 0) grievance(f, o, -8, s);
        for (int o = 0; o < powers(); ++o) if (F(o).kind == PowerKind::Guild) warm(f, o, -4);
        note(f, j.from, -1, us + " stopped a cart between " + siteName(j.from) + " and " + siteName(j.to) + ", and took goods worth " + coin(loot), 1, false); break; }
      case Plot::Beating: {
        Person& p = c.P(them); if (!p.inTown || p.act.kind == Act::Jail) break;
        const bool out = seen(0.55f, s); const int32_t e = event(t, Ev::Fight, out ? me : None, them, p.act.place, 0, 2, out ? f : -1); p.injury = clampf(p.injury + 0.4f, 0, 1); p.health = std::max(5.0f, p.health - 10); c.noteLife(them, e); if (out) gathered(c, e, p.act.place);
        if (!p.player) c.interrupt(p, 2);
        grievance(f, s.foe, out ? -16.0f : -6.0f, s); feud(f, s.foe, out ? 8.0f : 0.0f); note(f, t, s.foe, a + " left " + b + " of " + foe + " bleeding in " + site, 1, out); break; }
      case Plot::Murder: {
        Person& p = c.P(them); if (!c.resident(p) || p.player || p.act.kind == Act::Jail || p.act.place < 0) break;
        w.lastKilling = today(); const bool out = seen(0.45f, s); const Id at = p.act.place; const int32_t e = event(t, Ev::Murdered, out ? me : None, them, at, out ? 0 : me + 1, 3, out ? f : -1); c.noteLife(them, e); if (out) gathered(c, e, at);
        for (Id q : std::vector<Id>(c.houseOf(p).members)) if (q != them) c.learn(c.P(q), e, out ? me : None, None, 0, 1);
        tellSome(t, e, out ? me : None, 12); const int h1 = F(f).house, h2 = F(s.foe).house >= 0 ? F(s.foe).house : p.house; c.die(c.P(them)); grievance(f, s.foe, out ? -45.0f : -14.0f, s); feud(f, s.foe, out ? 45.0f : 12.0f);
        note(f, t, s.foe, a + " killed " + b + " of " + foe + " in " + site + " for " + us, 3, out); chronicle(out ? a + " of " + us + " murdered " + b + " of " + foe + " in " + site : b + " of " + foe + " was found murdered in " + site + ", and nobody was charged", t, out ? h1 : h2, out && h1 != h2 ? h2 : -1, out ? s.agent : s.target, 3); break; }
      case Plot::Pact: case Plot::Truce: {
        const bool truce = s.plot == Plot::Truce; if (!truce && (w.stance(f, s.foe) < 0 || w.stance(f, s.foe) > 70)) break;
        if (truce && d.chance(0.35f - trait(F(s.foe).lead, Kindness) * 0.3f)) { note(f, t, s.foe, us + " offered peace, and " + foe + " laughed at it", 1, false); break; }
        warm(f, s.foe, truce ? 45.0f : 28.0f); if (F(f).house >= 0 && F(s.foe).house >= 0) feud(f, s.foe, truce ? -30.0f : -10.0f); const bool quiet = F(f).kind == PowerKind::Outlaw || F(s.foe).kind == PowerKind::Outlaw; const int32_t e = event(t, Ev::Pact, me, None, c.findPlace(PlaceKind::Hall, None), truce ? 1.0f : 0.0f, quiet ? 0 : 2, f);
        c.events_.back().tale = cap(us) + " and " + foe + (truce ? " made peace" : " made a pact"); if (!quiet) tellSome(t, e, me, 10);
        note(f, t, s.foe, us + " and " + foe + (truce ? " made peace" : " made a pact"), 2, !quiet); if (!quiet && !oldNews(f, s.foe, truce)) chronicle(us + " and " + foe + (truce ? " made peace" : " made a pact"), t, F(f).house, F(s.foe).house, F(f).lead, 2); break; }
      case Plot::Strike: {
        Business& shop = c.B(s.place); if (!shop.open || shop.owner != them || shop.staff.empty()) break;
        const float win = std::min(shop.coin * 0.3f, 160.0f); if (win < 10) break;
        shop.coin -= win; for (Id p : shop.staff) if (p != shop.owner) c.houseOf(c.P(p)).coin += win / static_cast<float>(std::max<size_t>(1, shop.staff.size() - 1)); const int32_t e = event(t, Ev::Strike, me, them, shop.place, win, 2, f); gathered(c, e, shop.place); for (Id p : std::vector<Id>(shop.staff)) if (p != shop.owner) c.learn(c.P(p), e, me, None, 0, 1);
        tellSome(t, e, me, 8); if (s.foe >= 0) grievance(f, s.foe, -9, s); note(f, t, s.foe, "the workers at " + shop.name + " in " + site + " stopped work until " + b + " raised their pay", 1, true); break; }
      case Plot::Seize: case Plot::Topple: hall(s, me); break;
      default: break;
    }
  }

  // The High Hall of the city, and with it the whole region.
  void hall(const Scheme& s, Id me) {
    const int f = s.by; Town& c = T(0); const bool topple = s.plot == Plot::Topple || w.crown >= 0; const int old = w.crown; float for_ = F(f).hold[0], against = 6 + (old >= 0 ? F(old).hold[0] + 6 : 0.0f);
    for (int o = 0; o < powers(); ++o) if (o != f && o != old && F(o).standing) { const float v = old >= 0 ? w.stance(f, o) - w.stance(old, o) : w.stance(f, o); (v > 0 ? for_ : against) += F(o).hold[0] * std::min(1.0f, std::fabs(v) / 60); }
    if (old < 0 && w.pocket[0] == f) for_ += 10;
    for_ *= 1 + c.view_[ix(f)] * 0.004f; if (old >= 0) against *= 1 + c.view_[ix(old)] * 0.006f;
    const float odds = clampf(for_ / std::max(1.0f, for_ + against), 0.08f, 0.92f); const Id place = c.findPlace(PlaceKind::Hall, None); const std::string us = F(f).name, lead = nameOf(F(f).lead), region = r.name_;
    if (!d.chance(odds)) {
      const int32_t e = event(0, Ev::Threat, me, c.mayor_ != me ? c.mayor_ : None, place, 0, 3, f); c.events_.back().kind = Ev::Defected; c.events_.back().tale = cap(us) + " tried to take the High Hall and failed"; tellSome(0, e, me, 40); c.view_[ix(f)] = clampf(c.view_[ix(f)] - 12, -100, 100); F(f).coin *= 0.6f; if (old >= 0) warm(f, old, -40);
      Person& p = c.P(me); if (!p.player && c.resident(p)) c.arrest(p, e); note(f, 0, old, us + " tried to take the High Hall and failed", 3, true); chronicle(us + " tried to take the High Hall of " + c.name_ + " and failed", 0, F(f).house, old >= 0 ? F(old).house : -1, F(f).lead, 3); return;
    }
    const std::string was = w.lord >= 0 ? nameOf(w.lord) : ""; const bool takes = !(topple && (F(f).kind == PowerKind::Hands || F(f).kind == PowerKind::Temple));
    if (takes) { w.crown = static_cast<int16_t>(f); w.lord = F(f).lead; w.crownDay = today(); } else { w.crown = -1; w.lord = -1; w.crownDay = today(); }
    const int32_t e = event(0, takes ? Ev::Seized : Ev::Toppled, me, None, place, 0, 3, f); if (takes) c.events_.back().tale = lead + " of " + us + " took the High Hall and calls " + region + " theirs"; tellSome(0, e, me, 60); gathered(c, e, place);
    for (int t = 1; t < towns(); ++t) { for (int k = 0; k < 6; ++k) { Tale tale; Memory m; m.event = e; m.blamed = me; m.day = today(); m.strength = 0.8f; m.firsthand = false; m.retellings = 1; if (!r.tell(0, m, tale, true)) break; Town& o = T(t); const Id p = d.below(static_cast<int>(o.people_.size())); if (o.resident(o.P(p)) && o.age(o.P(p)) > 14) r.remember(t, p, tale); } }  // riders carry it
    for (int o = 0; o < powers(); ++o) if (o != f) warm(f, o, takes ? -14.0f : 8.0f);
    if (old >= 0) { warm(f, old, -45); feud(f, old, 35); }
    const std::string text = takes ? lead + " of " + us + " took the High Hall of " + c.name_ + (old >= 0 ? " from " + was : "") + ", and rules " + region : us + " threw " + was + " out of the High Hall, and " + c.name_ + " went back to its mayor"; note(f, 0, old, text, 3, true); chronicle(text, 0, F(f).house, old >= 0 ? F(old).house : -1, F(f).lead, 3);
  }

  // ---- quiet changes: people who switch sides, rivals within, the watch catching up
  void unrest() {
    for (int t = 0; t < towns(); ++t) for (size_t i = 0; i < T(t).people_.size(); ++i) {
      Person& p = T(t).people_[i]; if (!counts(p) || p.faction < 0 || p.away) continue;
      const int f = p.faction; if (p.rank == Leader || !d.chance(0.0012f * (1 - p.trait[Honesty]) * (1 + p.trait[Ambition]) * (F(f).coin < 60 ? 3.0f : 1.0f) + (T(t).age(p) > 76 ? 0.05f : 0.0f))) continue;
      if (F(f).kind == PowerKind::House && p.house == F(f).house) continue;
      const std::string n = T(t).fullName(p.id); leave(t, p); const int32_t e = event(t, Ev::Defected, p.id, None, p.act.place, 0, F(f).kind == PowerKind::Outlaw ? 0 : 1, f); T(t).noteLife(p.id, e); note(f, t, -1, n + " turned their back on " + F(f).name, 1, F(f).kind != PowerKind::Outlaw);
    }
    for (int f = 0; f < powers(); ++f) {  // a captain who thinks they could do it better
      Power& q = F(f); if (!q.standing || q.lead < 0 || q.lead == kPlayerSoul || !d.chance(0.006f)) continue;
      int32_t best = -1; float top = 0; int at = 0; for (int t = 0; t < towns(); ++t) for (const Person& p : T(t).people_) if (counts(p) && p.faction == f && p.rank == Captain && p.jailUntilDay <= today() && (q.kind != PowerKind::House || p.house == q.house)) { const float s = presence(t, p) + p.trait[Ambition] * 15; if (s > top) { top = s; best = p.soul; at = t; } }
      const Person* l = who(q.lead); if (best < 0 || !l || top < presence(homeOf(q.lead), *l) - 4) continue;
      const std::string was = nameOf(q.lead); q.lead = best; q.seat = static_cast<int16_t>(at); if (w.crown == f) w.lord = best; note(f, at, -1, nameOf(best) + " pushed " + was + " aside and now leads " + q.name, 2, q.kind != PowerKind::Outlaw); if (q.kind != PowerKind::Outlaw) chronicle(nameOf(best) + " pushed " + was + " aside to lead " + q.name, at, q.house, -1, best, 2);
    }
    for (int f = 0; f < powers(); ++f) if (F(f).kind == PowerKind::Outlaw && F(f).standing && d.chance(F(f).heat * 0.004f)) {  // the watch gets lucky
      std::vector<std::pair<int, Id>> v; for (int t = 0; t < towns(); ++t) { if (w.pocket[ix(t)] == f) continue; for (const Person& p : T(t).people_) if (counts(p) && !p.away && p.faction == f && p.jailUntilDay <= today()) v.push_back({t, p.id}); }
      if (v.empty()) continue;
      const auto [t, id] = v[ix(d.below(static_cast<int>(v.size())))]; Town& c = T(t); Person& p = c.P(id); const int32_t e = c.happen(Ev::Arrest, id, None, c.findPlace(PlaceKind::Watch, None), 0, 2); c.events_.back().power = static_cast<int16_t>(f); c.noteLife(id, e); gathered(c, e, p.act.place); p.jailUntilDay = today() + 25 + d.below(20); c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); F(f).heat *= 0.6f; note(f, t, -1, "the watch caught " + c.fullName(id) + " in " + siteName(t), 1, true);
    }
    for (int a = 0; a < powers(); ++a) for (int b = a + 1; b < powers(); ++b) if (F(a).standing && F(b).standing) { const float v = w.stance(a, b); warm(a, b, (nature(a, b) - v) * 0.012f); }
    for (int f = 0; f < powers(); ++f) if (!F(f).standing && today() - F(f).fellDay > 150 && d.chance(0.08f)) { if (rise(f, F(f).kind, static_cast<int16_t>(dateOf(r.now_).year))) { census(); note(f, F(f).seat, -1, F(f).name + " rose in " + siteName(F(f).seat), 2, F(f).kind != PowerKind::Outlaw); } }
  }

  // Once a week the sworn come together, where others can see them walk in.
  void meetings() {
    for (int t = 0; t < towns(); ++t) { Town& c = T(t); for (const Person& p : c.people_) {
      if (!counts(p) || p.away || p.faction < 0 || p.rank < Captain || (dateOf(r.now_).dayOfYear / 7 + p.faction) % 2) continue;
      const PowerKind k = F(p.faction).kind; const Id place = k == PowerKind::Temple ? c.findPlace(PlaceKind::Temple, None) : k == PowerKind::Guild ? c.findPlace(PlaceKind::Hall, None) : k == PowerKind::House && c.houseOf(p).home >= 0 ? c.houseOf(p).home : c.findPlace(PlaceKind::Tavern, None);
      if (place < 0) continue;
      Gathering g; g.kind = GatherKind::Meeting; g.place = place; g.start = c.now_ - c.now_ % kDay + ((p.faction % 5) + 1) * kDay + hm(19); g.end = g.start + 90; g.a = p.id; g.b = None; g.held = false; g.power = p.faction; bool twice = false; for (const Gathering& o : c.gatherings_) twice = twice || (o.kind == GatherKind::Meeting && o.power == g.power); if (!twice) c.gatherings_.push_back(g);
    } }
  }

  void daily() {
    for (size_t i = 0; i < w.schemes.size();) { if (w.schemes[i].due > today()) { ++i; continue; } const Scheme s = w.schemes[i]; w.schemes.erase(w.schemes.begin() + static_cast<std::ptrdiff_t>(i)); carry(s); i = 0; }
    if (w.task.kind != TaskKind::None && today() > w.task.due) { note(w.mine, w.task.town, -1, "you never did what was asked of you", 1, false); w.favour = std::max(0.0f, w.favour - 5); w.task = {}; }
    const int day = static_cast<int>(today() % kDaysPerWeek);
    if (day == 1) { census(); grip(); purses(); unrest(); meetings(); hunted(); }
    for (int f = 0; f < powers(); ++f) if (day == (f * 3 + 2) % kDaysPerWeek) scheme(f);
  }
  void hunted() {  // powers the player has crossed do not only talk about it
    if (r.player_ < 0) return;
    if (r.foes_.why != Region::Quarrel::None && r.foes_.until < r.now_) r.foes_ = Region::Foes();
    Town& c = T(r.player_); if (c.player_ < 0 || !c.P(c.player_).inTown) return;
    for (int f = 0; f < powers(); ++f) if (F(f).standing && w.mine != f && w.regard[ix(f)] < -45 && d.chance(0.3f)) { const int32_t a = agentIn(f, r.player_, true); if (a < 0) continue; if (r.byHand_) { if (r.foes_.why == Region::Quarrel::None) { r.foes_.why = Region::Quarrel::Sent; r.foes_.power = static_cast<int16_t>(f); r.foes_.count = static_cast<int16_t>(2 + d.below(3)); r.foes_.until = r.now_ + 2 * kDay; r.foes_.asks = 20; } break; } const Id m = in(r.player_, a); const int32_t e = event(r.player_, Ev::Fight, m, c.player_, c.P(c.player_).act.place, 0, 2, f); gathered(c, e, c.P(c.player_).act.place); Household& h = c.houseOf(c.P(c.player_)); const float took = std::min(h.coin, 20.0f); h.coin -= took; F(f).coin += took; w.regard[ix(f)] += 12; note(f, r.player_, -1, nameOf(a) + " and some friends found you, and took " + coin(took) + ". " + cap(F(f).name) + " had not forgotten", 2, true); break; }
  }
};

void Region::raisePowers() {
  powers_ = std::make_unique<Powers>(); Powers& w = *powers_; const PowerKind kinds[] = {PowerKind::House, PowerKind::House, PowerKind::House, PowerKind::Guild, PowerKind::Hands, PowerKind::Temple, PowerKind::Outlaw}; const size_t n = 7, t = towns_.size();
  w.list.resize(n); w.ruler.assign(t, -1); w.pocket.assign(t, -1); w.pocketed.assign(t, -1); w.regard.assign(n, 0); w.seen.assign(t, 0); w.dice = rng_.next(); w.lastFire = w.lastKilling = w.crownDay = static_cast<int32_t>(now_ / kDay) - 60;
  for (auto& x : towns_) { x->view_.assign(n, 0); x->powers_ = powers_.get(); }
  Intrigue g(*this); std::vector<PowerKind> want(kinds, kinds + 7);
  for (size_t i = 0; i < n; ++i) g.rise(static_cast<int>(i), want[i], static_cast<int16_t>(history_->to));
  g.census(); for (int k = 0; k < 14; ++k) g.grip();
  w.log.clear();
}

void Region::intrigue() { if (powers_ && !powers_->list.empty()) Intrigue(*this).daily(); }

void Region::robbedOnRoad(int power, int town, Id carter) {
  Town& w = at(town); const Id gate = w.findPlace(PlaceKind::Gate, None); const int32_t e = w.happen(Ev::Raided, None, carter, gate, 0, 2); w.events_.back().power = static_cast<int16_t>(power); w.learn(w.P(carter), e, None, None, 0, 1); w.witness(e, gate);
  Person& p = w.P(carter); if (rng_.chance(0.3f)) p.injury = clampf(p.injury + 0.2f, 0, 1);
}

// ---------------------------------------------------------------- the player

void Region::watchPlayer() {
  if (player_ < 0 || !powers_ || powers_->list.empty()) return;
  Intrigue g(*this); Powers& w = *powers_;
  for (int t = 0; t < size(); ++t) {
    Town& c = at(t); const std::vector<Event>& ev = c.events_; size_t k = ev.size(); while (k > 0 && ev[k - 1].id > w.seen[ix(t)]) --k;
    for (; k < ev.size(); ++k) {
      const Event e = ev[k]; w.seen[ix(t)] = e.id; if (e.origin >= 0 || c.player_ < 0) continue;
      const bool mine = e.a == c.player_ && e.power < 0; const Id other = e.b;
      if (mine && other >= 0 && other != c.player_) { const int f = c.P(other).faction; if (f >= 0) { const float v = e.kind == Ev::Fight ? -14.0f : e.kind == Ev::Poisoned ? -18.0f : e.kind == Ev::Made ? std::max(0.0f, 4 * e.amount) : e.kind == Ev::Theft ? -10.0f : e.kind == Ev::Threat ? -9.0f : e.kind == Ev::Insult ? -4.0f : e.kind == Ev::Gift ? std::min(6.0f, 1 + e.amount * 0.1f) : e.kind == Ev::Helped ? 3.0f : 0.0f; if (v != 0 && w.task.soul != c.P(other).soul) g.regard(f, v); if (v < 0 && f == w.mine) w.favour = std::max(0.0f, w.favour + v * 0.6f); } }
      if (w.task.kind == TaskKind::None || w.task.town != t || w.mine < 0) continue;
      const Id aim = w.task.soul >= 0 ? c.localOf(w.task.soul) : None; bool done = false;
      if (w.task.kind == TaskKind::Threaten) done = e.kind == Ev::Threat && mine && e.b == aim;
      if (w.task.kind == TaskKind::Give) done = (e.kind == Ev::Gift || e.kind == Ev::Made) && mine && e.b == aim;
      if (w.task.kind == TaskKind::Whisper) done = e.kind == Ev::Rumour && e.b == aim && c.now_ - e.t < 60 && t == player_;
      if (w.task.kind == TaskKind::Steal) done = e.kind == Ev::Theft && mine && e.place == w.task.place;
      if (done) finishTask();
    }
  }
  if (w.task.kind == TaskKind::Message && w.task.town == player_) { Town& c = at(player_); const Id aim = c.localOf(w.task.soul); if (aim >= 0 && c.player_ >= 0) if (const Rel* k = c.findRel(aim, c.player_)) if (k->lastMetDay == c.today() && k->familiarity > static_cast<float>(w.task.place)) finishTask(); }
}

void Region::finishTask() {
  Powers& w = *powers_; if (w.mine < 0) { w.task = {}; return; }
  Intrigue g(*this); Power& f = g.F(w.mine); Town& c = at(player_); const TaskKind k = w.task.kind; const float pay = std::min(f.coin * 0.2f, k == TaskKind::Steal || k == TaskKind::Threaten ? 22.0f : 12.0f); w.task = {};
  f.coin -= pay; c.houseOf(c.P(c.player_)).coin += pay; w.favour += k == TaskKind::Message ? 9.0f : 12.0f; g.regard(w.mine, 4);
  const uint8_t rank = w.rank >= Leader ? static_cast<uint8_t>(Leader) : w.favour >= 60 ? static_cast<uint8_t>(RightHand) : w.favour >= 24 ? static_cast<uint8_t>(Captain) : static_cast<uint8_t>(Sworn);
  g.note(w.mine, player_, -1, "you did what was asked, and " + f.name + " paid you " + coin(pay), 1, false); if (rank > w.rank) { w.rank = rank; g.note(w.mine, player_, -1, "you are now " + std::string(rankName(f.kind, rank)) + " in " + f.name, 2, false); }
  setPlayerFaction();
}

void Region::setPlayerFaction() { for (auto& t : towns_) if (t->player_ >= 0) { t->P(t->player_).faction = powers_->mine; t->P(t->player_).rank = powers_->rank; } }

DeedResult Region::askToJoin(Id member) {
  sync(); Powers& w = *powers_; if (player_ < 0) return {false, ""};
  Town& c = at(player_); DeedResult near = c.approach(member); if (!near.ok) return near;
  sync(); const Person& p = c.P(member); if (c.asleep(p)) return {false, p.given + " is asleep."};
  const int f = p.faction; if (f < 0) return {false, p.given + " looks puzzled. \"Join what?\""};
  if (w.mine == f) return {false, "\"You're already one of us,\" says " + p.given + "."};
  if (w.mine >= 0) return {false, "\"You're sworn to " + w.list[ix(w.mine)].name + ". Come back when you aren't,\" says " + p.given + "."};
  const Rel* k = c.findRel(member, c.player_); const float like = (k ? k->affection * 0.7f + k->trust * 0.5f : 0.0f) + w.regard[ix(f)] * 0.6f; const Power& q = w.list[ix(f)]; const Person& me = c.P(c.player_);
  float bar = q.kind == PowerKind::House ? 16.0f : q.kind == PowerKind::Outlaw ? 18.0f : q.kind == PowerKind::Guild ? 10.0f : 4.0f; if (q.kind == PowerKind::House && me.house == q.house) bar = -20;
  if (q.kind == PowerKind::Outlaw && like < 6) return {false, "\"I don't know what you mean,\" says " + p.given + ", and watches you until you leave."};
  if (like < bar) { c.advance(2); sync(); return {false, w.regard[ix(f)] < -15 ? "\"After what you've done to us? No,\" says " + p.given + "." : "\"We don't know you well enough,\" says " + p.given + ". \"Talk to our people. Be useful to them. Then ask again.\""}; }
  w.mine = static_cast<int16_t>(f); w.rank = Sworn; w.favour = 0; w.task = {}; setPlayerFaction(); const std::string n = p.given; { Intrigue g(*this); if (q.kind != PowerKind::Outlaw) g.event(player_, Ev::Joined, c.player_, None, c.P(c.player_).act.place, 0, 1, f); for (int o = 0; o < g.powers(); ++o) if (o != f) g.regard(o, w.stance(f, o) * 0.12f); g.note(f, player_, -1, "you swore to " + q.name, 2, q.kind != PowerKind::Outlaw); }
  c.advance(2); sync();
  return {true, q.kind == PowerKind::House && me.house == q.house ? "\"Blood is blood,\" says " + n + ". You are sworn to " + q.name + "." : n + " takes your hand and doesn't let go straight away. \"Then you're one of us.\" You are sworn to " + q.name + "."};
}

DeedResult Region::leavePower() {
  Powers& w = *powers_; if (w.mine < 0) return {false, "You answer to nobody."};
  const int f = w.mine; const std::string n = w.list[ix(f)].name; { Intrigue g(*this); if (w.list[ix(f)].lead == kPlayerSoul) w.list[ix(f)].lead = -2; g.regard(f, w.rank >= Captain ? -45.0f : -25.0f); w.mine = -1; w.rank = 0; w.favour = 0; w.task = {}; setPlayerFaction(); g.census(); }
  return {true, "You walk away from " + n + ". They will not forget it quickly."};
}

DeedResult Region::askTask(Id member) {
  sync(); Powers& w = *powers_; if (player_ < 0 || w.mine < 0) return {false, "You answer to nobody."};
  Town& c = at(player_); DeedResult near = c.approach(member); if (!near.ok) return near;
  sync(); const Person& p = c.P(member); if (c.asleep(p)) return {false, p.given + " is asleep."};
  if (p.faction != w.mine) return {false, p.given + " is not one of yours."};
  if (w.task.kind != TaskKind::None) return {false, "\"Finish what you've got first,\" says " + p.given + ". \"" + taskText() + "\""};
  if (w.rank == Leader) return {false, "\"You tell us,\" says " + p.given + "."};
  Intrigue g(*this); Task t; const int f = w.mine; const Power& q = w.list[ix(f)]; t.given = g.today(); t.due = g.today() + 14; const std::string n = p.given; const int32_t asker = p.soul; const bool clean = q.kind == PowerKind::Temple || q.kind == PowerKind::Hands;
  for (int tries = 0; tries < 60 && t.kind == TaskKind::None; ++tries) {
    const int roll = g.d.below(10); const TaskKind k = roll < 4 ? TaskKind::Message : roll < 5 ? TaskKind::Give : roll < 7 ? TaskKind::Whisper : roll < 9 ? TaskKind::Threaten : TaskKind::Steal;
    if ((clean && (k == TaskKind::Threaten || k == TaskKind::Steal || k == TaskKind::Whisper)) || (q.kind == PowerKind::House && k == TaskKind::Steal)) continue;
    const int at_ = k == TaskKind::Message && g.d.chance(0.6f) ? g.d.below(size()) : player_; if (at_ != player_ && (minutesBetween(player_, at_) < 0 || minutesBetween(player_, at_) > 420)) continue;
    Town& u = at(at_); int enemy = -1; float low = -10; for (int o = 0; o < g.powers(); ++o) if (o != f && q.stance[ix(o)] < low && g.F(o).standing) { low = q.stance[ix(o)]; enemy = o; }
    if (k == TaskKind::Steal) { const Id b = g.someBusiness(f, at_, enemy, false); if (b < 0) continue; t.kind = k; t.town = static_cast<int16_t>(at_); t.place = u.B(b).place; break; }
    const Id x = g.d.below(static_cast<int>(u.people_.size())); const Person& o = u.P(x); if (!u.resident(o) || o.soul == asker || u.age(o) < 18 || o.jailUntilDay > g.today()) continue;
    if (k == TaskKind::Message ? o.faction != f : k == TaskKind::Give ? o.faction >= 0 || u.houseOf(o).coin > 90 : enemy >= 0 ? o.faction != enemy : o.faction == f || !(o.business >= 0 && u.B(o.business).owner == x)) continue;
    t.kind = k; t.town = static_cast<int16_t>(at_); t.soul = o.soul; if (k == TaskKind::Message) { const Rel* m = u.player_ >= 0 ? u.findRel(x, u.player_) : nullptr; t.place = m ? static_cast<int32_t>(m->familiarity) : -1; }
  }
  if (t.kind == TaskKind::None) return {false, "\"Nothing just now. Ask me tomorrow,\" says " + n + "."};
  w.task = t; return {true, "\"" + taskText() + "\" " + n + " says it quietly. \"Two weeks. Don't write it down.\""};
}

std::string Region::taskText() const {
  const Task& t = powers_->task; if (t.kind == TaskKind::None) return "";
  const Town& c = town(t.town); const Id i = t.soul >= 0 ? c.localOf(t.soul) : None; const std::string n = i >= 0 ? c.fullName(i) : "", where = t.town == player_ ? "" : " in " + c.name();
  switch (t.kind) {
    case TaskKind::Message: return "Find " + n + where + " and speak with them. They'll know what it means.";
    case TaskKind::Threaten: return "Frighten " + n + where + ". Don't hurt anybody.";
    case TaskKind::Whisper: return "Start a rumour about " + n + where + ".";
    case TaskKind::Give: return "Give " + n + where + " some coin, and let people see it.";
    case TaskKind::Steal: return "Empty the strongbox at " + c.places()[ix(t.place)].name + where + ".";
    default: return "";
  }
}

DeedResult Region::challenge() {
  sync(); Powers& w = *powers_; if (w.mine < 0 || player_ < 0) return {false, "You answer to nobody."};
  if (w.rank < RightHand) return {false, "Nobody would follow you yet. Do more for them first."};
  if (w.rank == Leader) return {false, "You already lead."};
  Intrigue g(*this); Power& q = g.F(w.mine); int with = 0, all = 0; for (int t = 0; t < size(); ++t) { const Town& c = town(t); if (c.player_ < 0) continue; for (const Person& p : c.people_) if (g.counts(p) && p.faction == w.mine) { ++all; const Rel* k = c.findRel(p.id, c.player_); with += k && k->affection > 8; } }
  const Person* l = g.who(q.lead); const float odds = clampf(0.25f + (w.favour - 60) * 0.006f + static_cast<float>(with) / static_cast<float>(std::max(8, all)) - (l ? g.presence(g.homeOf(q.lead), *l) * 0.004f : 0.0f), 0.05f, 0.9f); const std::string was = g.nameOf(q.lead), n = q.name;
  if (g.d.chance(odds)) { q.lead = kPlayerSoul; w.rank = Leader; w.task = {}; if (w.crown == w.mine) w.lord = kPlayerSoul; setPlayerFaction(); g.census(); const std::string me = g.nameOf(kPlayerSoul); g.note(w.mine, player_, -1, "you took " + n + " from " + was, 3, q.kind != PowerKind::Outlaw); if (q.kind != PowerKind::Outlaw) g.chronicle(me + " took " + n + " from " + was, player_, q.house, -1, -1, 2); return {true, std::to_string(with) + (with == 1 ? " of them stands" : " of them stand") + " with you when it matters. " + was + " leaves the room without a word. " + cap(n) + " is yours."}; }
  g.regard(w.mine, -40); g.note(w.mine, player_, -1, "you tried to take " + n + " from " + was + ", and failed", 2, false); w.mine = -1; w.rank = 0; w.favour = 0; w.task = {}; setPlayerFaction();
  return {true, "You say it out loud, and nobody moves. " + was + " smiles. You are no longer welcome in " + n + "."};
}

float Region::cost(const Order& o) const { return Intrigue(const_cast<Region&>(*this)).cost(o.plot, clampi(o.town, 0, size() - 1)); }

std::string Region::chance(const Order& o) const {
  const Powers& w = *powers_; if (w.mine < 0 || w.rank != Leader) return "Only a leader can give orders.";
  if (o.town < 0 || o.town >= size() || o.foe >= static_cast<int>(w.list.size()) || o.plot == Plot::None || o.plot >= Plot::Count) return "That can't be done.";
  int going = 0; for (const Scheme& s : w.schemes) going += s.by == w.mine; if (going >= 3) return "Your people are busy with three things already.";
  const float c = cost(o); if (w.list[ix(w.mine)].coin < c) return "It would cost " + coin(c) + ", and there isn't that much.";
  if (o.plot == Plot::Raid && w.list[ix(w.mine)].kind != PowerKind::Outlaw) return "Your people don't rob carts.";
  if (o.plot == Plot::Strike && w.list[ix(w.mine)].kind != PowerKind::Hands) return "Only a workers' brotherhood can call one.";
  if ((o.plot == Plot::Slander || o.plot == Plot::Beating || o.plot == Plot::Murder || o.plot == Plot::Burn || o.plot == Plot::Pact || o.plot == Plot::Truce) && (o.foe < 0 || o.foe == w.mine || !w.list[ix(o.foe)].standing)) return "Against whom?";
  if (o.plot == Plot::Pact && w.stance(w.mine, o.foe) < 0) return "They don't trust you enough.";
  if ((o.plot == Plot::Seize || o.plot == Plot::Topple) && (w.crown == w.mine || (o.plot == Plot::Topple && w.crown < 0))) return "There is nothing to take.";
  return "";
}

DeedResult Region::order(const Order& o) {
  sync(); const std::string no = chance(o); if (!no.empty()) return {false, no};
  Intrigue g(*this); Scheme s; s.plot = o.plot; s.by = powers_->mine; s.town = static_cast<int16_t>(o.plot == Plot::Seize || o.plot == Plot::Topple ? 0 : o.town); s.foe = static_cast<int16_t>(o.foe); s.ordered = true;
  if (!g.plan(s)) return {false, "You have nobody in " + sites_[ix(s.town)].name + " who could do that, or nobody to do it to."};
  g.launch(s, 2 + g.d.below(3)); return {true, g.nameOf(s.agent) + " will see to it within a few days."};
}

DeedResult Region::betray(int32_t scheme) {
  sync(); Powers& w = *powers_; if (w.mine < 0 || player_ < 0) return {false, "You know nothing worth selling."};
  for (Scheme& s : w.schemes) if (s.id == scheme && s.by == w.mine && !s.betrayed) {
    if (w.rank == Leader) return {false, "It was your order."};
    Intrigue g(*this); s.betrayed = true; const int f = w.mine; const std::string n = g.F(f).name; Town& c = at(player_); float pay = 25; if (s.foe >= 0) { pay = std::min(g.F(s.foe).coin * 0.2f, 70.0f); g.F(s.foe).coin -= pay; g.regard(s.foe, 28); } else { pay = std::min(pay, std::max(0.0f, c.treasury_)); c.treasury_ -= pay; } c.houseOf(c.P(c.player_)).coin += pay;
    const std::string to = s.foe >= 0 ? g.F(s.foe).name : "the watch"; std::string t = cap(to) + " paid you " + coin(pay) + " for the warning.";
    if (g.d.chance(0.35f)) { g.regard(f, -70); w.mine = -1; w.rank = 0; w.favour = 0; w.task = {}; setPlayerFaction(); g.note(f, player_, -1, "you sold them out, and " + n + " found out", 2, true); t += " Somebody saw you do it. " + cap(n) + " knows."; } else { g.note(f, player_, -1, "you sold a secret to " + to, 1, false); t += " Nobody has worked out who talked. Yet."; }
    return {true, t};
  }
  return {false, "That is no longer worth anything."};
}

bool Region::powersSound() const {
  const Powers& w = *powers_; const int n = static_cast<int>(w.list.size()), t = size(), h = static_cast<int>(history_->houses.size()), m = static_cast<int>(history_->marks.size()); auto in = [](int v, int k) { return v >= -1 && v < k; };
  auto soul = [&](int32_t s) { if (s == -1 || s == -2) return true; if (s == kPlayerSoul) return player_ >= 0 && town(player_).player_ >= 0; if (s < 0 || homeOf(s) >= t) return false; const Id i = town(homeOf(s)).localOf(s); return i >= 0 && i < static_cast<int>(town(homeOf(s)).people_.size()); };
  if (n < 1 || n > 40 || w.ruler.size() != ix(t) || w.pocket.size() != ix(t) || w.pocketed.size() != ix(t) || w.regard.size() != ix(n) || w.seen.size() != ix(t) || !in(w.crown, n) || !in(w.mine, n) || w.rank > Leader || !soul(w.lord) || w.task.kind > TaskKind::Steal || w.task.town < 0 || w.task.town >= t || !soul(w.task.soul)) return false;
  if (w.task.kind == TaskKind::Steal ? w.task.place < 0 || w.task.place >= static_cast<int>(town(w.task.town).places_.size()) : w.task.kind != TaskKind::None && w.task.soul < 0) return false;
  for (const Power& p : w.list) if (p.kind >= PowerKind::Count || p.name.empty() || !in(p.house, h) || !in(p.mark, m) || p.seat < 0 || p.seat >= t || p.hold.size() != ix(t) || p.stance.size() != ix(n) || p.last.size() != ix(kPlots) || !soul(p.lead)) return false;
  for (int i = 0; i < t; ++i) { if (!in(w.ruler[ix(i)], n) || !in(w.pocket[ix(i)], n) || town(i).view_.size() != ix(n)) return false; for (const Person& p : town(i).people_) if (!in(p.faction, n) || p.rank > Leader) return false; for (const Event& e : town(i).events_) if (!in(e.power, n)) return false; for (const Gathering& g : town(i).gatherings_) if (!in(g.power, n) || g.kind > GatherKind::Trial || (g.kind == GatherKind::Trial && (g.a < 0 || g.a >= static_cast<int>(town(i).people_.size()) || g.b < None || g.b >= static_cast<int>(town(i).people_.size()) || g.place < 0 || g.place >= static_cast<int>(town(i).places_.size()))) || (g.kind == GatherKind::Meeting && (g.power < 0 || g.a < 0 || g.a >= static_cast<int>(town(i).people_.size()) || g.place < 0 || g.place >= static_cast<int>(town(i).places_.size())))) return false; }
  for (const Scheme& s : w.schemes) { if (s.plot >= Plot::Count || s.by < 0 || s.by >= n || s.town < 0 || s.town >= t || !in(s.foe, n) || !soul(s.agent) || !soul(s.target) || s.place < -1) return false; const int k = s.plot == Plot::Burn ? static_cast<int>(town(s.town).places_.size()) : static_cast<int>(town(s.town).businesses_.size()); if (s.place >= k || ((s.plot == Plot::Burn || s.plot == Plot::Racket || s.plot == Plot::Buyout || s.plot == Plot::Strike) && (s.place < 0 || s.target < 0)) || ((s.plot == Plot::Slander || s.plot == Plot::Beating || s.plot == Plot::Murder || s.plot == Plot::Pact || s.plot == Plot::Truce) && s.foe < 0) || ((s.plot == Plot::Slander || s.plot == Plot::Beating || s.plot == Plot::Murder || s.plot == Plot::Bribe) && s.target < 0)) return false; }
  for (const Racket& k : w.rackets) if (k.by < 0 || k.by >= n || k.town < 0 || k.town >= t || k.business < 0 || k.business >= static_cast<int>(town(k.town).businesses_.size())) return false;
  for (const Deedlog& l : w.log) if (!in(l.by, n) || !in(l.town, t) || !in(l.foe, n)) return false;
  for (const Journey& j : journeys_) if (!in(j.robbed, n)) return false;
  return true;
}

// ---------------------------------------------------------------- what people say about it

std::string Town::powerTalk(const Person& p, bool trusted) const {
  if (!powers_ || powers_->list.empty()) return "The mayor, I suppose. Nobody else has asked for the job.";
  const Powers& w = *powers_; const int a = age(p); if (a < 14) return p.trait[Courage] > 0 ? "My friend's brother is in a gang. He says." : "The grown-ups stop talking when I come in.";
  if (p.visitor && p.livesIn >= 0) { const int u = w.ruler[static_cast<size_t>(p.livesIn)]; return u < 0 ? "Here? I couldn't tell you. At home nobody's really in charge." : "Here? I couldn't tell you. Back in " + siteName(p.livesIn) + " it's " + w.list[static_cast<size_t>(u)].name + "."; }
  const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 31u + 5u); const int u = w.ruler[static_cast<size_t>(index_)]; std::string t;
  auto heart = [&](int f) { float v = opinion(f) + p.trait[Kindness] * 6 - 4; if (p.faction == f) v += 70; else if (p.faction >= 0) v += w.stance(p.faction, f) * 0.6f; const Power& q = w.list[static_cast<size_t>(f)]; if (past_ && p.house >= 0 && q.house >= 0) v -= past_->grudge(p.house, q.house) * 0.5f; for (const Memory& m : p.memories) if (const Event* e = findEvent(m.event)) if (e->power == f) v += impactOf(e->kind).moral * m.strength * 45; return v; };
  if (p.faction >= 0 && (!secretive(p) || trusted)) {
    const Power& q = w.list[static_cast<size_t>(p.faction)]; t = p.rank == Leader ? "You're looking at who speaks for " + q.name + ". " : "I'm sworn to " + q.name + ", so I'm not the one to ask for a fair answer. ";
    if (secretive(p)) t = p.rank == Leader ? "Keep your voice down. " + cap(q.name) + " answers to me. " : "Keep your voice down. I run with " + q.name + ", and you didn't hear it from me. ";
    if (u == p.faction) t += name_ + " is ours, more or less."; else if (u >= 0) t += "For now it's " + w.list[static_cast<size_t>(u)].name + " here. For now."; else t += "Nobody has a proper grip on " + name_ + " yet.";
    int foe = -1; float low = -35; for (size_t o = 0; o < q.stance.size(); ++o) if (q.stance[o] < low && w.list[o].standing) { low = q.stance[o]; foe = static_cast<int>(o); }
    if (foe >= 0) t += " And if you deal with " + w.list[static_cast<size_t>(foe)].name + ", don't tell me about it.";
    return t;
  }
  for (const Racket& k : w.rackets) if (k.town == index_ && B(k.business).owner == p.id) return trusted ? "I pay " + w.list[static_cast<size_t>(k.by)].name + " every week so that nothing happens to my windows. Now you know who runs things." : "Ask somebody else. Please.";
  if (w.crown >= 0 && s % 3 == 0) { const float v = heart(w.crown); const std::string n = w.list[static_cast<size_t>(w.crown)].name; return cap(n) + " sits in the High Hall" + (kind_ == SiteKind::City ? "" : ", a long way from here") + ". " + (v > 15 ? "I've seen worse. At least somebody decides things now." : v < -15 ? "We had a mayor, and a vote. Remember that." : "The taxes are the same whoever's chair it is."); }
  if (u < 0) {
    const char* const open[] = {"Nobody, really. The mayor tries.", "Whoever shouts loudest that week.", "Depends who you ask, and who's listening.", "You're looking at a town that hasn't made up its mind."};
    t = open[s % 4]; int near = -1; float most = 6; for (size_t f = 0; f < w.list.size(); ++f) { const Power& q = w.list[f]; if (q.standing && q.kind != PowerKind::Outlaw && q.hold[static_cast<size_t>(index_)] > most) { most = q.hold[static_cast<size_t>(index_)]; near = static_cast<int>(f); } }
    if (near < 0) return t + (p.trait[Courage] > 0.1f ? " Suits me." : " It worries me at night.");
    const float v = heart(near); const std::string n = w.list[static_cast<size_t>(near)].name;
    return t + " " + cap(n) + (s / 4 % 2 ? " would like it to be them. " : " come closest. ") + (v > 15 ? "I hope they manage it." : v > 0 ? "We could do worse." : v > -15 ? "I'd as soon nobody did." : "Over my dead body.");
  }
  const Power& q = w.list[static_cast<size_t>(u)]; const float v = heart(u); const std::string n = q.name;
  t = q.kind == PowerKind::Outlaw ? "I'll say this once. " + cap(n) + ". Not the mayor, not the watch. " : s % 3 == 0 ? "On paper, the mayor. In truth, " + n + ". " : s % 3 == 1 ? cap(n) + ". Nothing much happens in " + name_ + " without them. " : "You'll want to be polite to " + n + ". ";
  t += v > 22 ? (s % 2 ? "They look after people here." : "And I'm glad of it.") : v > 4 ? (s % 2 ? "They're fair, mostly." : "They keep their word, which is more than most.") : v > -14 ? (p.trait[Courage] > 0 ? "I keep out of it, and they keep out of my way." : s % 2 ? "I keep out of it." : "I keep my head down and pay what I owe.") : v > -35 ? "I wouldn't mind seeing the back of them." : "They're thieves with better coats.";
  const Memory* best = nullptr; float top = 0.25f; for (const Memory& m : p.memories) if (const Event* e = findEvent(m.event)) if (e->power == u && impactOf(e->kind).gravity * m.strength > top) { top = impactOf(e->kind).gravity * m.strength; best = &m; }
  if (best) t += " " + describe(*findEvent(best->event), best->blamed, p.id) + ".";
  if (!best && p.trait[Sociability] > 0.15f && q.lead >= 0 && q.kind != PowerKind::Outlaw) for (const Power& o : w.list) if (o.standing && &o != &q && o.stance[static_cast<size_t>(u)] < -45) { t += " " + cap(o.name) + " can't stand it."; break; }
  if (w.pocket[static_cast<size_t>(index_)] >= 0 && trusted) t += " And I'd look hard at the mayor's new boots.";
  return t;
}

// ---- people who mean the player harm, in a game that shows them
void Region::footpads(Minute t) {
  if (foes_.why != Quarrel::None && foes_.until < t) foes_ = Foes();  // they got tired of waiting
  if (!powers_ || !history_ || player_ < 0 || foes_.why != Quarrel::None) return;
  const int hour = static_cast<int>(t % kDay) / 60; const bool dark = hour >= 21 || hour < 5;
  const Town& c = at(player_); const float purse = c.households_[ix(c.P(c.player_).household)].coin; if (purse < 12) return;  // nobody robs a beggar
  for (size_t f = 0; f < powers_->list.size(); ++f) {
    const Power& q = powers_->list[f]; if (!q.standing || q.kind != PowerKind::Outlaw || q.mark < 0 || q.members < 1 || powers_->mine == static_cast<int>(f)) continue;
    const Mark& m = history_->marks[ix(q.mark)]; const float dx = cell_.x - static_cast<float>(m.x), dy = cell_.y - static_cast<float>(m.y); if (dx * dx + dy * dy > 49) continue;
    Intrigue g(*this); if (!g.d.chance(dark ? 0.04f : 0.016f)) continue;
    foes_.why = Quarrel::Robbers; foes_.power = static_cast<int16_t>(f); foes_.count = static_cast<int16_t>(std::min(2 + g.d.below(3), std::max(1, static_cast<int>(q.members)))); foes_.until = t + 60; foes_.asks = std::floor(std::min(120.0f, std::max(10.0f, purse * 0.3f))); return;
  }
}
std::string Region::foesText() const {
  if (foes_.why == Quarrel::None || player_ < 0) return "";
  if (foes_.why == Quarrel::Brawl) { const Town& c = town(player_); return c.P(foes_.who).given + " puts their fists up."; }
  const std::string us = powers_->list[ix(foes_.power)].name, n = foes_.count == 1 ? "One" : foes_.count == 2 ? "Two" : foes_.count == 3 ? "Three" : "Four";
  if (foes_.why == Quarrel::Sent) return n + (foes_.count == 1 ? " person walks" : " people walk") + " straight towards you, and " + (foes_.count == 1 ? "does" : "do") + " not look away. \"" + cap(us) + " would like a word.\"";
  return n + (foes_.count == 1 ? " of " : " of ") + us + (foes_.count == 1 ? " steps" : " step") + " out in front of you. \"" + coin(foes_.asks) + ", and you walk on.\"";
}
DeedResult Region::squareUp(Id who) {
  sync(); if (player_ < 0 || (foes_.why == Quarrel::Brawl && now_ < foes_.until)) return {false, ""};
  Town& c = at(player_); const DeedResult r = c.approach(who); if (!r.ok) return r;
  Person& q = c.P(who); if (c.age(q) < 16 || c.age(q) > 75 || q.illness > 0.4f || q.act.kind == Act::Jail) return {false, "You think better of it."};
  if (c.asleep(q)) return {false, q.given + " is asleep."};
  const Id place = c.P(c.player_).act.place; const bool stands = q.trait[Courage] > -0.3f && q.injury < 0.4f;
  const int32_t e = c.happen(stands ? Ev::Fight : Ev::Threat, c.player_, who, place, 0, 2); c.witness(e, place); c.noteLife(c.player_, e); c.noteLife(who, e);
  Rel& x = c.rel(who, c.player_); x.affection = clampf(x.affection - 20, -100, 100); x.trust = clampf(x.trust - 20, -100, 100); x.lastMetDay = static_cast<int32_t>(now_ / kDay);
  if (!stands) { x.fear = clampf(x.fear + 30, 0, 100); return {false, q.given + " backs away with both hands open. They are not going to fight you."}; }
  foes_ = Foes(); foes_.why = Quarrel::Brawl; foes_.who = who; foes_.count = 1; foes_.until = now_ + 60; c.interrupt(q, 2); return {true, foesText()};
}
float Region::foesStruck(float hit, std::string& text) {
  if (foes_.why != Quarrel::Brawl) return mauled(hit, text);
  if (player_ < 0) return 0;
  Town& c = at(player_); harm(player_, c.player_, hit); return c.P(c.player_).injury;
}
DeedResult Region::payFoes() {
  if (player_ < 0 || (foes_.why != Quarrel::Robbers && foes_.why != Quarrel::Sent)) return {false, ""};
  Town& c = at(player_); Household& h = c.houseOf(c.P(c.player_)); if (h.coin < foes_.asks) return {false, "You do not have that much, and they can see it."};
  const int f = foes_.power; const float took = foes_.asks; const bool sent = foes_.why == Quarrel::Sent; h.coin -= took; powers_->list[ix(f)].coin += took; float& v = powers_->regard[ix(f)]; v = clampf(v + (sent ? 15.0f : 2.0f), -100, 100);
  { Intrigue g(*this); g.note(f, player_, -1, sent ? "you paid " + powers_->list[ix(f)].name + " " + coin(took) + " to let it rest" : powers_->list[ix(f)].name + " took " + coin(took) + " from you on the road", 1, false); }
  foes_ = Foes(); wary_ = now_ + 360; return {true, sent ? "They count it in front of you. \"We never met,\" says one of them." : "They count it, and step aside. \"Safe roads,\" says one of them, and means it."};
}
DeedResult Region::foesOver(int felled, Bout how) {
  sync(); const Foes was = foes_; foes_ = Foes(); if (was.why == Quarrel::None || player_ < 0) return {false, ""};
  Town& c = at(player_); const Id me = c.player_; const bool down = how == Bout::Down; std::string text;
  if (was.why == Quarrel::Brawl) {
    Person& q = c.P(was.who); Rel& x = c.rel(was.who, me);
    if (how == Bout::Won) { harm(player_, was.who, 0.35f); x.fear = clampf(x.fear + 15 - q.trait[Courage] * 12, 0, 100); text = q.given + " stays down, and holds up a hand. It is over."; }
    else if (down) { x.respect = clampf(x.respect - 8, -100, 100); c.P(me).injury = std::min(c.P(me).injury, 0.45f); text = "It goes badly for you. " + q.given + " leaves you in the dirt."; }
    else { x.respect = clampf(x.respect - 14, -100, 100); text = q.given + " shouts something after you. People will remember that you ran."; }
    return {how == Bout::Won, text};
  }
  const int f = was.power; Power& p = powers_->list[ix(f)]; float& v = powers_->regard[ix(f)]; const bool sent = was.why == Quarrel::Sent; const std::string us = p.name; wary_ = now_ + 360;
  if (down) {
    Household& h = c.houseOf(c.P(me)); const float took = std::floor(std::min(h.coin, sent ? 20.0f : std::max(was.asks, h.coin * 0.5f))); h.coin -= took; p.coin += took; v = clampf(v + (sent ? 12.0f : 0.0f), -100, 100);
    { Intrigue g(*this); if (sent) { const int32_t a = g.agentIn(f, player_, true); const Id m = a < 0 ? None : g.in(player_, a); if (m >= 0) { const int32_t e = g.event(player_, Ev::Fight, m, me, c.P(me).act.place, 0, 2, f); c.witness(e, c.P(me).act.place); } }
      g.note(f, player_, -1, sent ? "some people from " + us + " found you, and took " + coin(took) + ". They had not forgotten" : us + " left you lying by the road, and took " + coin(took), 2, sent); }
    c.P(me).injury = std::min(c.P(me).injury, 0.6f); advance(sent ? 40 : 90); foes_ = Foes();
    text = std::string("You lie where you fell until your head stops ringing. ") + (took >= 1 ? coin(took) + " of yours went with them." : "You had nothing they wanted, which did not help.");
  } else if (how == Bout::Won) {
    v = clampf(v - (sent ? 4.0f : 8.0f), -100, 100); if (!sent) { p.heat = std::max(0.0f, p.heat - 6); const float spoils = std::min(p.coin, static_cast<float>(3 + felled * 4)); p.coin -= spoils; c.houseOf(c.P(me)).coin += spoils; for (size_t o = 0; o < powers_->list.size(); ++o) if (powers_->list[o].kind == PowerKind::Guild) powers_->regard[o] = clampf(powers_->regard[o] + 3, -100, 100); text = "They run, and leave " + coin(spoils) + " in the grass. Every carter on this road will drink to you."; }
    else text = "They pick each other up and go. " + cap(us) + " will hear how it went.";
    Intrigue g(*this); g.note(f, player_, -1, sent ? "the people " + us + " sent after you came back limping" : "you drove off " + us + " by the road", 2, true);
  } else text = sent ? "You have lost them, for now." : "Nobody is following you any more.";
  return {how == Bout::Won, text};
}

}  // namespace hz
