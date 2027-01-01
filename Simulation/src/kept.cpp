// Animals that live with people: whose they are, how they are treated, and what they make of it.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string up(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coin(float c) { const int n = static_cast<int>(c + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
struct Breed { const char* one; bool meat; float years, grown, hunger, fight, pace, risk; int price; };  // grown: days until it can work; pace: how much faster than walking
const Breed kBreed[kKins] = {
  {"dog", true, 12, 120, 10, 0.5f, 0, 0.05f, 12}, {"cat", true, 15, 90, 0, 0, 0, 0, 3}, {"horse", false, 26, 336, 9, 0.3f, 1.9f, 0.1f, 180},
  {"falcon", true, 15, 90, 6, 0.1f, 0, 0.05f, 90}, {"truffle pig", false, 14, 120, 10, 0.1f, 0, 0.02f, 30}, {"wolf", true, 13, 200, 12, 1.1f, 0, 0.3f, 0},
  {"bear", true, 26, 336, 14, 3.2f, 1.3f, 0.55f, 0}, {"boar", false, 13, 200, 10, 0.8f, 0, 0.3f, 0}, {"deer", false, 14, 200, 7, 0, 0, 0.02f, 0},
  {"mountain goat", false, 14, 200, 6, 0.2f, 0, 0.04f, 0}, {"aurochs", false, 22, 336, 13, 1.6f, 1.25f, 0.35f, 0}, {"gryphon", true, 70, 168, 13, 4.5f, 4, 0.6f, 0}, {"lake serpent", true, 300, 336, 12, 5, 2.2f, 0.6f, 0}};
const Breed& breed(Kin k) { return kBreed[ix(clampi(static_cast<int>(k), 0, kKins - 1))]; }
constexpr int32_t kMost = 12, kFollow = 2;          // how many the player can keep, and how many will come along at once
constexpr float kWon = 100;                         // what it takes before a wild one follows somebody home
bool wild(Kin k) { return k >= Kin::Wolf; }
const char* const kDog[] = {"Biscuit", "Bramble", "Tinker", "Moss", "Pepper", "Button", "Rook", "Hazel", "Nettle", "Bandit", "Cricket", "Sorrel", "Patch", "Juniper", "Barley", "Captain"};
const char* const kCat[] = {"Soot", "Duchess", "Mitten", "Crumb", "Whisper", "Ginger", "Pudding", "Shadow", "Bishop", "Thimble"};
const char* const kHorse[] = {"Dapple", "Chestnut", "Old Tom", "Clover", "Thunder", "Daisy", "Plough", "Major", "Willow", "Copper", "Bess", "Ember"};
const char* const kOther[] = {"Flint", "Ash", "Briar", "Storm", "Fern", "Rowan", "Onyx", "Saffron", "Tansy", "Heron", "Birch", "Slate"};
std::string someName(Kin k, Rng& d) { const int n = d.below(1 << 16); return k == Kin::Dog ? kDog[n % 16] : k == Kin::Cat ? kCat[n % 10] : k == Kin::Horse ? kHorse[n % 12] : kOther[n % 12]; }
const char* coatOf(const Animal& a) {
  static const char* const dog[] = {"shaggy grey", "brown and white", "black", "wire-haired yellow"}; static const char* const cat[] = {"ginger", "black", "tabby", "white-footed"}; static const char* const horse[] = {"bay", "dapple grey", "chestnut", "black"}; static const char* const rest[] = {"dark", "pale", "scarred", "fine-looking"};
  const int c = a.coat % 4; return a.kind == Kin::Dog ? dog[c] : a.kind == Kin::Cat ? cat[c] : a.kind == Kin::Horse ? horse[c] : rest[c];
}
std::string a_(const std::string& s) { return (s.find_first_of("aeiou") == 0 ? "an " : "a ") + s; }
}  // namespace

const char* kinName(Kin k) { return breed(k).one; }
bool ridden(Kin k) { return breed(k).pace > 0; }
Kin kinOf(Beast b) {
  switch (b) { case Beast::Wolf: return Kin::Wolf; case Beast::Bear: return Kin::Bear; case Beast::Boar: return Kin::Boar; case Beast::Deer: return Kin::Deer; case Beast::Goat: return Kin::Goat; case Beast::Aurochs: return Kin::Aurochs; case Beast::Gryphon: return Kin::Gryphon; case Beast::Serpent: return Kin::Serpent; default: return Kin::Count; }
}

struct Keeper {
  Region& r; Animals& w; Rng d{1};
  explicit Keeper(Region& region) : r(region), w(*region.kept_) { d.s = w.dice; }
  ~Keeper() { w.dice = d.s; }
  Keeper(const Keeper&) = delete;
  Keeper& operator=(const Keeper&) = delete;

  Town& T(int i) { return *r.towns_[ix(i)]; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  Animal* find(int32_t id) { for (Animal& a : w.list) if (a.id == id) return &a; return nullptr; }
  bool mine(const Animal& a) const { return a.owner == kPlayerSoul; }
  int count() const { int n = 0; for (const Animal& a : w.list) n += mine(a); return n; }
  float age(const Animal& a) const { return static_cast<float>(today() - a.born) / kDaysPerYear; }
  bool grown(const Animal& a) const { return static_cast<float>(today() - a.born) >= breed(a.kind).grown; }
  void tell(const std::string& s) { w.news = w.newsDay == today() && !w.news.empty() ? w.news + " " + s : s; w.newsDay = today(); }
  Person* who(int32_t soul, int& t) { t = soul == kPlayerSoul ? r.player_ : soul < 0 ? -1 : r.homeOf(soul); if (t < 0 || t >= r.size()) return nullptr; const Id i = soul == kPlayerSoul ? T(t).player_ : T(t).localOf(soul); return i < 0 ? nullptr : &T(t).P(i); }

  Animal& add(Kin k, int32_t owner, int town, int32_t daysOld) {
    Animal a; a.id = w.next++; a.kind = k; a.name = someName(k, d); a.female = d.chance(0.5f); a.coat = static_cast<uint8_t>(d.below(4)); a.bold = clampf(d.bell() * 0.4f, -1, 1); a.warm = clampf(d.bell() * 0.4f + (wild(k) ? -0.15f : 0.2f), -1, 1);
    a.born = today() - daysOld; a.owner = owner; a.town = static_cast<int16_t>(town); a.skill = wild(k) ? 0.0f : d.range(15, 60); w.list.push_back(a); return w.list.back();
  }
  void stock(int t) {  // what the households of a town already have
    Town& c = T(t);
    for (const Household& h : c.households_) {
      if (h.guest || h.home < 0) continue;
      Id head = None; for (Id i : h.members) if (c.resident(c.P(i)) && c.age(c.P(i)) >= 18 && (head < 0 || c.P(i).trait[Kindness] > c.P(head).trait[Kindness])) head = i;
      if (head < 0) continue;
      const Person& p = c.P(head);
      if (d.chance(0.24f + p.trait[Kindness] * 0.08f)) { const int old = d.between(60, 9 * kDaysPerYear); add(Kin::Dog, p.soul, t, old).trust = d.range(55, 95); }
      if (d.chance(0.25f)) { const int old = d.between(60, 11 * kDaysPerYear); add(Kin::Cat, p.soul, t, old); }
      if (p.business < 0 || c.B(p.business).owner != head) continue;
      const BizKind b = c.B(p.business).kind;
      if (d.chance(b == BizKind::Farm || b == BizKind::Pasture ? 0.8f : b == BizKind::Store || b == BizKind::Mill || b == BizKind::Woodcutter || b == BizKind::Mine ? 0.45f : 0.05f)) { const int old = d.between(3 * kDaysPerYear, 16 * kDaysPerYear); add(Kin::Horse, p.soul, t, old).skill = 60; }
      if (b == BizKind::Farm && d.chance(0.25f)) { const int old = d.between(1, 8) * kDaysPerYear; add(Kin::Pig, p.soul, t, old); }
    }
  }

  // ---- a day in their lives
  void bereaved(Animal& a, Town& c, const Person& late) {
    a.waits = late.soul; a.since = today(); a.owner = -1; a.drawn = 0;
    if (a.kind == Kin::Dog) return;
    for (Id i : late.household >= 0 ? c.houseOf(late).members : std::vector<Id>{}) if (i != late.id && c.resident(c.P(i)) && c.age(c.P(i)) >= 14) { take(a, c.P(i)); return; }
  }
  void take(Animal& a, const Person& p) { a.owner = p.soul; a.waits = -1; a.trust = 45; a.drawn = 0; }
  Id waitingAt(const Animal& a) {  // the door they left by
    int t = -1; const Person* p = who(a.waits, t); Town& c = T(a.town); if (p && t == a.town) { const Event* how = nullptr; for (size_t e = c.events_.size(); e-- > 0;) if (c.events_[e].b == p->id && (c.events_[e].kind == Ev::Death || c.events_[e].kind == Ev::Mauled || c.events_[e].kind == Ev::FellInWar || c.events_[e].kind == Ev::Vanished)) { how = &c.events_[e]; break; } if (p->household >= 0 && !(how && how->kind != Ev::Death)) { const Id home = c.houseOf(*p).home; if (home >= 0 && home < static_cast<Id>(c.places_.size())) return home; } }
    return c.findPlace(PlaceKind::Gate, None);
  }
  void mourning(Animal& a) {
    Town& c = T(a.town); const int days = today() - a.since; int t = -1; const Person* late = who(a.waits, t);
    if (days == 3 && late && t == a.town) { const Id at = waitingAt(a); const int32_t e = c.happen(Ev::Waited, None, late->id, at, c.L(at).kind == PlaceKind::Gate ? 1.0f : 0.0f, 1); c.witness(e, at); if (late->household >= 0) for (Id i : c.houseOf(*late).members) if (c.resident(c.P(i))) c.learn(c.P(i), e, None, None, 0, 1); }
    if (days < 14 || !d.chance(0.05f)) return;
    Id best = None; float top = 0.25f;  // somebody who cannot walk past it any longer
    for (const Person& p : c.people_) { if (!c.resident(p) || c.age(p) < 12 || p.household < 0 || c.houseOf(p).home < 0) continue; float s = p.trait[Kindness] * 0.5f; if (late && t == a.town) { if (p.household == late->household) s += 0.6f; if (const Rel* q = c.findRel(p.id, late->id)) s += q->affection * 0.008f; } if (s > top) { top = s; best = p.id; } }
    if (best < 0) return;
    const int32_t e = c.happen(Ev::TakenIn, best, late && t == a.town ? late->id : None, c.P(best).act.place, 0, 1); c.learn(c.P(best), e, best, None, 0, 1); c.witness(e, c.P(best).act.place); take(a, c.P(best));
  }
  void gone(Animal& a, const std::string& why) { if (w.riding == a.id) w.riding = -1; if (mine(a)) tell(a.name + " " + why); a.owner = -2; }
  bool feeds(Household& h, Kin k) { static const Good meat[] = {Good::Meat, Good::Fish, Good::Livestock}, plants[] = {Good::Vegetables, Good::Grain, Good::Bread}; for (Good g : breed(k).meat ? meat : plants) { float& have = h.pantry[static_cast<int>(g)]; if (have >= 1) { have -= 1; return true; } } return false; }

  void mineDaily(Animal& a) {
    const Breed& b = breed(a.kind); int t = -1; const Person* p = who(kPlayerSoul, t); if (!p) return; if (a.with) a.town = static_cast<int16_t>(r.player_);
    const Season s = dateOf(r.now_).season; a.hurt = std::max(0.0f, a.hurt - 0.03f); a.grudge = std::max(0.0f, a.grudge - 0.25f);
    a.fed = clampf(a.fed - b.hunger * (b.meat || s == Season::Winter ? 1.0f : 0.4f), 0, 100);
    if (a.fed < 50) { Town& c = T(a.town); if (c.player_ >= 0 && c.P(c.player_).household >= 0 && feeds(c.houseOf(c.P(c.player_)), a.kind)) a.fed = std::min(100.0f, a.fed + 35); else if (wild(a.kind) && d.chance(0.5f)) a.fed += 20; }  // what it can find for itself
    if (a.fed < 20) a.trust = clampf(a.trust - 4, 0, 100); else if (a.trust < 60) a.trust += 0.3f;
    // What was done to it is paid back, when it chooses.
    if (a.grudge > 12 && d.chance(a.grudge * 0.0016f * (1.2f + a.bold))) {
      const float hit = clampf(b.risk * d.range(0.5f, 1.0f), 0.03f, 0.6f); a.grudge *= 0.6f;
      if (a.town != r.player_ || r.outside_ || b.risk < 0.03f) { gone(a, "is gone. The rope has been bitten through."); return; }
      Town& c = T(r.player_); const Id me = c.player_; r.harm(r.player_, me, r.turned(hit)); const int32_t e = c.happen(Ev::Bitten, None, me, c.P(me).act.place, static_cast<float>(a.kind), 1); c.witness(e, c.P(me).act.place); tell(a.name + (a.kind == Kin::Horse || a.kind == Kin::Aurochs ? " kicked you, without any warning." : " turned on you, without any warning.") + " It had not forgotten."); return;
    }
    if (a.trust < 8 && d.chance(0.12f)) gone(a, wild(a.kind) ? "has gone back to the wild." : "has run away.");
  }
  void daily() {
    for (Animal& a : w.list) {
      const Breed& b = breed(a.kind); const float years = age(a); if (years > b.years * 0.8f && d.chance((years - b.years * 0.8f) * 0.012f / (b.years * 0.1f))) { gone(a, "died in the night, of nothing but age."); continue; }
      if (mine(a)) { mineDaily(a); continue; }
      if (a.owner == -1) { mourning(a); continue; }
      int t = -1; const Person* p = who(a.owner, t); if (!p) { a.owner = -2; continue; }
      if (!p->alive) { a.town = static_cast<int16_t>(t); bereaved(a, T(t), *p); continue; }
      if (!p->inTown && !p->away) { a.owner = -2; continue; }  // left the Vale, and it went along
      a.town = static_cast<int16_t>(t); a.trust = clampf(a.trust + p->trait[Kindness] * 0.15f + 0.05f, 0, 100);
    }
    w.list.erase(std::remove_if(w.list.begin(), w.list.end(), [](const Animal& a) { return a.owner == -2; }), w.list.end());
    for (Wooing& q : w.wooed) if (today() - q.day > 3) q.trust -= 1;
    w.wooed.erase(std::remove_if(w.wooed.begin(), w.wooed.end(), [&](const Wooing& q) { return q.trust <= 0 || !r.wilds_->find(q.band); }), w.wooed.end());
    if (w.hatches > 0 && today() >= w.hatches && r.player_ >= 0) {
      w.hatches = 0; if (d.chance(0.85f) && count() < kMost) { Animal& a = add(Kin::Gryphon, kPlayerSoul, r.player_, 0); a.with = false; a.trust = 70; a.warm = clampf(a.warm + 0.3f, -1, 1); tell("The egg has hatched. " + a.name + " is the size of a goose, furious, and sure that you are its mother."); } else tell("The egg has gone cold. Nothing is going to come out of it."); }
    litters();
  }
  void litters() {  // pups and kittens go to whoever has room
    int have[kKins] = {}; for (const Animal& a : w.list) ++have[static_cast<int>(a.kind)];
    int homes = 0; for (const auto& t : r.towns_) homes += static_cast<int>(t->households_.size());
    for (Kin k : {Kin::Dog, Kin::Cat, Kin::Horse}) {
      if (static_cast<float>(have[static_cast<int>(k)]) > static_cast<float>(homes) * (k == Kin::Horse ? 0.06f : 0.24f) || !d.chance(0.5f)) continue;
      const int t = d.below(r.size()); Town& c = T(t); if (c.people_.empty()) continue; const Person& p = c.P(d.below(static_cast<int>(c.people_.size())));
      if (!c.resident(p) || c.age(p) < 10 || p.household < 0 || c.houseOf(p).home < 0 || (k == Kin::Horse && (p.business < 0 || c.B(p.business).owner != p.id))) continue;
      bool full = false; for (const Animal& a : w.list) if (a.kind == k && a.owner >= 0 && a.owner != kPlayerSoul && a.town == t) { const Id o = c.localOf(a.owner); full = full || (o >= 0 && c.P(o).household == p.household); }
      if (!full) { Animal& a = add(k, p.soul, t, 50); a.skill = 10; a.trust = 60; }
    }
  }

  // ---- with the player
  Animal* mount() { Animal* a = w.riding >= 0 ? find(w.riding) : nullptr; return a && mine(*a) && a->with ? a : nullptr; }
  std::string itsPeople(const Animal& a) { int t = -1; if (a.owner >= 0) { const Person* p = who(a.owner, t); return p ? T(t).fullName(p->id) : "nobody"; } return "nobody"; }
};

void Region::openKept(uint64_t seed) { kept_ = std::make_unique<Animals>(); kept_->dice = mix64(seed ^ 0x4b455054ULL); for (auto& t : towns_) t->kept_ = kept_.get(); Keeper g(*this); for (int t = 0; t < size(); ++t) g.stock(t); }
void Region::tending(int hour) { if (hour == 5) Keeper(*this).daily(); }

// ---------------------------------------------------------------- what the rest of the region asks of them

std::string Region::companion(int town, int32_t daysOld) { Keeper g(*this); Animal& a = g.add(Kin::Dog, kPlayerSoul, town, daysOld); a.trust = 88; a.skill = 48; a.with = true; return a.name; }
const Animal* Region::mount() const { return Keeper(const_cast<Region&>(*this)).mount(); }
static bool byWater(const RegionMap& m, const Site& s) { for (int y = -4; y <= 4; ++y) for (int x = -4; x <= 4; ++x) { const int u = s.x + x, v = s.y + y; if (u >= 0 && v >= 0 && u < m.n && v < m.n && (m.at(u, v) == Land::River || m.at(u, v) == Land::Sea)) return true; } return false; }
float Region::ridePace() const { const Animal* a = mount(); return !a || a->kind == Kin::Serpent ? 1.0f : std::max(1.0f, breed(a->kind).pace * (0.75f + a->skill * 0.0025f) * (a->fed < 20 ? 0.6f : 1.0f)); }
int Region::trek(int minutes) const { return std::max(1, static_cast<int>(static_cast<float>(minutes) / ridePace())); }
int Region::travelMinutes(int to) const {
  if (player_ < 0 || to < 0 || to >= size()) return -1;
  const int m = minutesBetween(player_, to); if (m < 0) return -1; const Animal* a = mount();
  if (a && a->kind == Kin::Serpent && byWater(map_, sites_[ix(player_)]) && byWater(map_, sites_[ix(to)])) return std::max(1, static_cast<int>(static_cast<float>(m) / breed(a->kind).pace));
  return trek(m);
}
float Region::beside(bool underground) const {
  float s = 0; Keeper g(const_cast<Region&>(*this)); for (const Animal& a : kept_->list) if (g.mine(a) && a.with && g.grown(a) && a.hurt < 0.6f && !(underground && ridden(a.kind))) s += breed(a.kind).fight * (0.3f + a.trust * 0.007f) * (0.7f + a.bold * 0.3f); return s;
}
float Region::noses(Kin k) const { for (const Animal& a : kept_->list) if (a.owner == kPlayerSoul && a.with && a.kind == k && a.hurt < 0.6f) return a.skill * 0.006f + a.trust * 0.004f; return 0; }
float Region::shielded(float hit, std::string& text) {
  Keeper g(*this); for (Animal& a : kept_->list) {
    if (!g.mine(a) || !a.with || breed(a.kind).fight < 0.3f || a.trust < 45 || !g.d.chance(a.trust * 0.004f * (1 + a.bold * 0.4f))) continue;
    a.hurt += hit * 1.1f / (0.6f + breed(a.kind).fight * 0.5f); if (a.hurt >= 1) { text += " " + a.name + " gets between you, and does not get up again."; g.gone(a, "died to keep you alive."); kept_->list.erase(std::remove_if(kept_->list.begin(), kept_->list.end(), [](const Animal& x) { return x.owner == -2; }), kept_->list.end()); } else text += " " + a.name + " gets between you, and is hurt instead of you."; return hit * 0.15f; }
  return hit;
}
Id Region::animalPlace(int32_t id) const {
  Keeper g(const_cast<Region&>(*this)); const Animal* a = kept_->find(id); if (!a) return None; const Town& c = town(a->town);
  if (a->owner == kPlayerSoul) { if (a->with) return outside_ || player_ < 0 ? None : town(player_).P(town(player_).player_).act.place; if (c.player_ >= 0) { const Id h = c.playerHome(); if (h >= 0) return h; } return c.findPlace(PlaceKind::Gate, None); }
  if (a->owner < 0) return g.waitingAt(*a);
  const Id o = c.localOf(a->owner); if (o < 0) return None; const Person& p = c.P(o); const Id home = p.household >= 0 ? c.houseOf(p).home : None;
  return a->kind == Kin::Dog && c.resident(p) && p.act.place >= 0 && p.act.kind != Act::Worship && p.act.kind != Act::Jail ? p.act.place : home;  // dogs go where their people go
}
std::vector<int32_t> Region::animalsHere() const { std::vector<int32_t> out; if (player_ < 0 || outside_) return out; const Town& c = town(player_); const Id at_ = c.P(c.player_).act.place; for (const Animal& a : kept_->list) if (a.town == player_ && a.owner != kPlayerSoul && animalPlace(a.id) == at_) out.push_back(a.id); return out; }
std::vector<int32_t> Region::waitingHere() const { std::vector<int32_t> out; if (player_ >= 0) for (const Animal& a : kept_->list) if (a.town == player_ && a.owner == -1) out.push_back(a.id); return out; }
std::vector<int32_t> Region::myAnimals() const { std::vector<int32_t> out; for (const Animal& a : kept_->list) if (a.owner == kPlayerSoul) out.push_back(a.id); return out; }

static std::string trustText(float t) { return t < 15 ? "It wants nothing to do with you." : t < 35 ? "It keeps its distance, and watches your hands." : t < 60 ? "It is used to you." : t < 85 ? "It trusts you." : "It would follow you anywhere."; }
std::string Region::animalText(int32_t id) const {
  Keeper g(const_cast<Region&>(*this)); const Animal* a = kept_->find(id); if (!a) return ""; const float years = g.age(*a);
  std::string s = up(a_(std::string(years < 0.5f ? "young " : "") + coatOf(*a) + " " + breed(a->kind).one)); const int y = static_cast<int>(years); if (y >= 1) s += ", " + std::to_string(y) + (y == 1 ? " year old" : " years old");
  s += a->bold > 0.35f ? ", and bold" : a->bold < -0.35f ? ", and shy" : ""; s += a->warm > 0.35f ? ". It takes to people easily." : a->warm < -0.35f ? ". It doesn't take to people." : ".";
  if (a->owner == -1) { int t = -1; const Person* p = g.who(a->waits, t); const int days = g.today() - a->since; s += " It has been waiting for " + (p ? town(t).fullName(p->id) : std::string("somebody")) + (days > 1 ? " for " + std::to_string(days) + " days." : " since yesterday."); return s + (a->drawn > 25 ? " It looks up when it hears you." : ""); }
  if (a->owner != kPlayerSoul) return s + " It belongs to " + g.itsPeople(*a) + ".";
  s += " " + trustText(a->trust); if (a->grudge > 12) s += " It flinches when you lift your arm, and it does not look away."; if (a->fed < 25) s += " It is hungry."; if (a->hurt > 0.15f) s += a->hurt > 0.6f ? " It is badly hurt." : " It is hurt, and mending."; if (!g.grown(*a)) s += " It is not grown yet."; return s;
}

// ---------------------------------------------------------------- buying, and looking after

std::vector<AnimalSale> Region::animalsForSale() const {
  std::vector<AnimalSale> out; if (player_ < 0 || outside_ || depths_->inside >= 0) return out; const Town& c = town(player_); bool pens = false; for (const Business& b : c.businesses_) pens = pens || (b.open && (b.kind == BizKind::Pasture || b.kind == BizKind::Farm)); if (!pens) return out;
  const uint64_t week = static_cast<uint64_t>(now_ / kDay / 7); const struct { Kin k; int in100; } all[] = {{Kin::Dog, 65}, {Kin::Cat, 80}, {Kin::Horse, 55}, {Kin::Pig, 35}, {Kin::Falcon, c.kind_ == SiteKind::Village ? 8 : 35}};
  for (const auto& q : all) { const uint64_t h = mix64(week * 131 + static_cast<uint64_t>(player_) * 17 + static_cast<uint64_t>(q.k) * 7); if (static_cast<int>(h % 100) < q.in100) out.push_back({q.k, static_cast<int>(static_cast<float>(breed(q.k).price) * (0.85f + static_cast<float>(h / 100 % 30) * 0.01f))}); }
  return out;
}
DeedResult Region::buyAnimal(Kin k) {
  sync(); int price = -1; for (const AnimalSale& s : animalsForSale()) if (s.kind == k) price = s.price; if (price < 0) return {false, "Nobody has one for sale here this week."};
  Town& c = at(player_); Household& h = c.houseOf(c.P(c.player_)); if (h.coin < static_cast<float>(price)) return {false, "You can't afford it. They want " + coin(static_cast<float>(price)) + "."}; Keeper g(*this); if (g.count() >= kMost) return {false, "You have as many animals as one person can look after."};
  h.coin -= static_cast<float>(price); Business* to = nullptr; for (Business& b : c.businesses_) if (b.open && (b.kind == BizKind::Pasture || (b.kind == BizKind::Farm && !to))) to = &b; (to ? to->coin : c.treasury_) += static_cast<float>(price);
  const int old = k == Kin::Horse ? g.d.between(4, 9) * kDaysPerYear : 60 + g.d.below(200); Animal& a = g.add(k, kPlayerSoul, player_, old); a.trust = 30 + a.warm * 10; if (k == Kin::Horse) a.skill = g.d.range(40, 70);
  int along = 0; for (const Animal& o : kept_->list) along += g.mine(o) && o.with; a.with = along < kFollow;
  return {true, "You pay " + coin(static_cast<float>(price)) + ". They called it " + a.name + ", and you can call it what you like."};
}
std::string Region::careRefusal(int32_t id, Care what) const {
  const Animal* a = kept_->find(id); if (!a) return "It is gone."; if (player_ < 0 || depths_->inside >= 0) return "Not from in here."; if (wilds_->facing >= 0) return facingText(); const bool own = a->owner == kPlayerSoul;
  if (!(own && a->with) && (a->town != player_ || outside_)) return "It is in " + town(a->town).name_ + ".";
  if (!own && what != Care::Sit && !(a->owner == -1 && what == Care::Feed)) return "It isn't yours.";
  if (a->careDay == static_cast<int32_t>(now_ / kDay) && (a->cared >> static_cast<int>(what) & 1)) return "You have done that today.";
  if (what == Care::Feed) { const Town& c = town(player_); const Household& h = c.houseOf(c.P(c.player_)); const auto has = [&](Good g) { return h.pantry[static_cast<int>(g)] >= 1; }; const bool meat = breed(a->kind).meat; if (!(meat ? has(Good::Meat) || has(Good::Fish) || has(Good::Livestock) : has(Good::Vegetables) || has(Good::Grain) || has(Good::Bread))) return meat ? "You have no meat or fish to give it." : "You have no grain, bread or vegetables to give it."; }
  if (what == Care::Train) { if (a->kind == Kin::Cat) return "It looks at you, and leaves."; if (a->fed < 25) return "It is too hungry to listen."; if (a->hurt > 0.5f) return "It is hurt. Let it rest."; }
  return "";
}
DeedResult Region::careFor(int32_t id, Care what) {
  sync(); if (what >= Care::Count) return {false, ""}; const std::string no = careRefusal(id, what); if (!no.empty()) return {false, no};
  { Animal& a = *Keeper(*this).find(id); const auto day = static_cast<int32_t>(now_ / kDay); if (a.careDay != day) { a.careDay = day; a.cared = 0; } a.cared = static_cast<uint8_t>(a.cared | 1u << static_cast<int>(what)); }
  advance(what == Care::Train ? 60 : what == Care::Sit ? 30 : 10);
  Keeper g(*this); Animal* p = g.find(id); if (!p) return {false, "It is gone."}; Animal& a = *p; Town& c = at(player_); Person& me = c.P(c.player_); std::string s;
  const float ease = 1 + a.warm * 0.5f;
  if (a.owner != kPlayerSoul) {
    if (what == Care::Feed) g.feeds(c.houseOf(me), a.kind);
    me.joy = clampf(me.joy + 4, 0, 100);
    if (a.owner >= 0) { const Id o = c.localOf(a.owner); if (o >= 0 && c.awakeHere(c.P(o), me.act.place)) { Rel& k = c.rel(o, me.id); k.affection = clampf(k.affection + 1, -100, 100); k.familiarity = clampf(k.familiarity + 2, 0, 100); } return {true, a.kind == Kin::Dog ? a.name + " leans its whole weight against your leg." : a.name + " allows it, for a while."}; }
    a.drawn += (what == Care::Feed ? 11.0f : 9.0f) * ease; if (a.drawn < 60) return {true, what == Care::Feed ? "It eats, and goes back to where it was." : "You sit down beside " + a.name + ". It goes on watching the way they went."};
    if (g.count() >= kMost) return {true, "It would come with you, but you have as many animals as one person can look after."};
    int t = -1; const Person* late = g.who(a.waits, t); const Id old = late && t == player_ ? late->id : None; a.owner = kPlayerSoul; a.waits = -1; a.since = 0; a.trust = 60; a.drawn = 0; int along = 0; for (const Animal& o : kept_->list) along += g.mine(o) && o.with; a.with = along < kFollow;
    const int32_t e = c.happen(Ev::TakenIn, me.id, old, me.act.place, 0, 1); c.witness(e, me.act.place); if (old >= 0 && c.P(old).household >= 0) for (Id i : c.houseOf(c.P(old)).members) if (c.resident(c.P(i))) c.learn(c.P(i), e, me.id, None, 0, 1);
    return {true, "You get up to go. " + a.name + " looks down the road once more, and then comes with you."};
  }
  switch (what) {
    case Care::Feed: g.feeds(c.houseOf(me), a.kind); a.trust = clampf(a.trust + (a.fed < 50 ? 5.0f : 2.5f) * ease, 0, 100); a.fed = std::min(100.0f, a.fed + 45); s = a.trust < 35 ? a.name + " waits until you have stepped back, and then eats." : a.name + " eats out of your hand."; break;
    case Care::Sit: a.trust = clampf(a.trust + 3 * ease, 0, 100); a.grudge = std::max(0.0f, a.grudge - 3); me.joy = clampf(me.joy + 6, 0, 100); s = a.trust < 35 ? "You sit down a little way off, and don't look at it. After a while it lies down too." : a.kind == Kin::Cat ? a.name + " sits on you, and the afternoon is over." : "You sit with " + a.name + ", and neither of you is in any hurry."; break;
    case Care::Train: { const float got = (3 + a.trust * 0.06f) * (1 - a.skill / 115); a.skill = clampf(a.skill + got, 0, 100); a.trust = clampf(a.trust + 1, 0, 100); a.fed = std::max(0.0f, a.fed - 6); s = a.trust < 30 ? a.name + " does it once, looking somewhere else." : a.skill > 75 ? a.name + " knows what you want before you say it." : a.name + " is beginning to understand you."; break; }
    default: a.skill = clampf(a.skill + 14, 0, 100); a.trust = clampf(a.trust - 12, 0, 100); a.grudge = clampf(a.grudge + 18, 0, 100); s = a.name + " does as it is told. It doesn't take its eyes off you."; c.witness(c.happen(Ev::Beaten, me.id, None, me.act.place, static_cast<float>(a.kind), 0), me.act.place); break;
  }
  return {true, s};
}
std::string Region::alongRefusal(int32_t id) const {
  const Animal* a = kept_->find(id); if (!a || a->owner != kPlayerSoul) return "It isn't yours."; if (a->with) return ""; if (a->town != player_ || outside_) return "It is in " + town(a->town).name_ + ".";
  if (a->trust < 20) return "It won't follow you yet.";
  int n = 0; for (const Animal& o : kept_->list) n += o.owner == kPlayerSoul && o.with; return n >= kFollow ? "Two are as many as will follow you at once." : "";
}
DeedResult Region::takeAlong(int32_t id, bool on) {
  sync(); const std::string no = alongRefusal(id); if (!no.empty()) return {false, no}; if (!on && outside_) return {false, "Not out here."}; Keeper g(*this); Animal& a = *g.find(id); a.with = on; a.town = static_cast<int16_t>(player_); if (!on && kept_->riding == id) kept_->riding = -1;
  return {true, on ? a.name + " gets up, and comes with you." : a.name + (at(player_).playerHome() >= 0 ? " stays at home." : " stays in the stable by the gate.")};
}
std::string Region::rideRefusal(int32_t id) const {
  const Animal* a = kept_->find(id); if (!a || a->owner != kPlayerSoul) return "It isn't yours."; if (!ridden(a->kind)) return "It is not big enough to carry you."; if (!Keeper(const_cast<Region&>(*this)).grown(*a)) return "It isn't grown yet."; if (!a->with) return "It isn't with you.";
  if (a->hurt > 0.5f) return "It is hurt.";
  if (a->trust < (wild(a->kind) ? 55.0f : 25.0f)) return "It won't have you on its back yet. It has to trust you more.";
  if (a->skill < 20) return "It has never carried anybody. Train it first.";
  return "";
}
DeedResult Region::ride(int32_t id) {
  sync(); if (id < 0 || id == kept_->riding) { const Animal* a = mount(); kept_->riding = -1; return {a != nullptr, a ? "You get down." : "You are on your own feet already."}; }
  const std::string no = rideRefusal(id); if (!no.empty()) return {false, no}; Keeper g(*this); Animal& a = *g.find(id);
  if (a.grudge > 15 && g.d.chance(a.grudge * 0.006f)) { Town& c = at(player_); a.grudge *= 0.7f; harm(player_, c.player_, turned(g.d.range(0.1f, 0.35f))); if (!outside_) { const int32_t e = c.happen(Ev::Bitten, None, c.player_, c.P(c.player_).act.place, static_cast<float>(a.kind), 1); c.witness(e, c.P(c.player_).act.place); } return {false, a.name + " waits until you are up, and then throws you. It remembers."}; }
  kept_->riding = id; return {true, a.kind == Kin::Gryphon ? a.name + " takes four long steps, and the ground drops away." : a.kind == Kin::Serpent ? "You settle behind " + a.name + "'s head, up to your knees in cold water." : "You get up on " + a.name + "'s back."};
}
bool Region::nameAnimal(int32_t id, const std::string& name) { Keeper g(*this); Animal* a = g.find(id); if (!a || !g.mine(*a) || name.empty() || name.size() > 40) return false; for (char ch : name) if (static_cast<unsigned char>(ch) < 32) return false; a->name = name; return true; }
DeedResult Region::letGo(int32_t id) {
  sync(); Keeper g(*this); Animal* a = g.find(id); if (!a || !g.mine(*a)) return {false, "It isn't yours."}; const std::string n = a->name; const bool back = wild(a->kind), fond = a->trust > 70; if (kept_->riding == id) kept_->riding = -1;
  kept_->list.erase(kept_->list.begin() + (a - kept_->list.data())); return {true, back ? fond ? n + " goes as far as the trees, and looks back for a long time." : n + " is gone before you have finished untying the rope." : "You find " + n + " a place with people who have a yard."};
}
std::string Region::speakRefusal() const { return magic_->known[static_cast<size_t>(School::Grow)] >= 20 ? "" : "You don't know how. It takes some skill in growing things, which is the same listening."; }
DeedResult Region::speakWith(int32_t id) {  // they care about very little, and say it very directly
  sync(); const std::string no = speakRefusal(); if (!no.empty()) return {false, no}; const Animal* a = kept_->find(id); if (!a) return {false, "It is gone."}; if (!(a->owner == kPlayerSoul && a->with) && (a->town != player_ || outside_)) return {false, "It isn't here."};
  const Kin k = a->kind; std::string s;
  if (a->owner == -1) s = "\"They went that way. They always come back from that way.\"";
  else if (a->owner == kPlayerSoul && a->grudge > 12) s = "\"I remember the stick.\"";
  else if (a->fed < 35) s = breed(k).meat ? "\"Meat.\" And after some thought: \"More meat.\"" : "\"The other field is better.\"";
  else if (a->hurt > 0.2f) s = "\"It hurts here. Don't touch it.\"";
  else if (a->owner == kPlayerSoul && a->trust < 35) s = "\"You smell of too many things.\"";
  else { static const char* const dog[] = {"\"You! It's you!\"", "\"Somebody was here. I shouted. They left.\"", "\"Are we going? I can go now.\""}; static const char* const cat[] = {"\"You may continue.\"", "\"There is a mouse. I am letting it worry.\"", "\"That chair is mine. So is that one.\""}; static const char* const horse[] = {"\"There was a bag. It moved.\"", "\"Heavy. You ate well.\"", "\"Grass.\""}; static const char* const rest[] = {"\"Quiet here. Good.\"", "\"You are slow, but you come back.\"", "\"Wind is turning.\""};
    const size_t n = static_cast<size_t>(mix64(static_cast<uint64_t>(now_ / 20) + static_cast<uint64_t>(a->id)) % 3); s = k == Kin::Dog ? dog[n] : k == Kin::Cat ? cat[n] : k == Kin::Horse ? horse[n] : rest[n]; }
  magic_->strain = std::min(100.0f, magic_->strain + 3); return {true, a->name + " looks at you properly for the first time. " + s};
}

// ---------------------------------------------------------------- winning over a wild one

float Region::wooed(int32_t band) const { for (const Wooing& q : kept_->wooed) if (q.band == band) return q.trust; return 0; }
std::string Region::approachRefusal(int32_t band, Manner how) const {
  const Band* b = wilds_->find(band); if (!b) return "They have moved on."; if (player_ < 0 || depths_->inside >= 0) return "Not from in here."; if (outside_) return "Set out from a town."; if (wilds_->facing >= 0) return "Something is standing in your way.";
  const Kin k = kinOf(b->kind); if (k == Kin::Count) return "Nobody has ever tamed one."; if (k == Kin::Gryphon) return "A grown gryphon bows to nobody. It has to be raised from the egg."; if (how == Manner::Rope && k == Kin::Serpent) return "There is no rope long enough.";
  const Town& c = town(player_); const Person& me = c.P(c.player_); if (me.injury > 0.6f) return "You are too badly hurt to go anywhere."; if (huntMinutes(band, Way::Stalk) > 1200) return "That is more than a day away. Get closer first.";
  for (const Wooing& q : kept_->wooed) if (q.band == band && q.day == static_cast<int32_t>(now_ / kDay)) return "You have been to them today. Let them think about it.";
  if (Keeper(const_cast<Region&>(*this)).count() >= kMost) return "You have as many animals as one person can look after.";
  if (how == Manner::Bait) { const Household& h = c.houseOf(me); const auto has = [&](Good g) { return h.pantry[static_cast<int>(g)] >= 2; }; if (breed(k).meat ? !has(Good::Meat) && !has(Good::Fish) : !has(Good::Vegetables) && !has(Good::Grain)) return breed(k).meat ? "You have no meat or fish to bring." : "You have no grain or vegetables to bring."; }
  return "";
}
float Region::approachOdds(int32_t band, Manner how) const {  // that it goes well
  const Band* b = wilds_->find(band); if (!b || player_ < 0) return 0; const Kin k = kinOf(b->kind); if (k == Kin::Count || k == Kin::Gryphon) return 0;
  const float had = wooed(band), craft = wilds_->craft, risk = breed(k).risk; const float gentle = magic_->known[static_cast<size_t>(School::Grow)] * 0.002f;
  const float p = how == Manner::Rope ? 0.42f - risk * 0.5f + craft * 0.003f + had * 0.003f + armed() * 0.03f : (how == Manner::Bait ? 0.8f : 0.74f) - risk * 0.45f + craft * 0.002f + had * 0.0035f + gentle - (b->legend >= 0 ? 0.15f : 0.0f) + (how == Manner::Bait && b->fed < 40 ? 0.08f : 0.0f);
  return clampf(p, 0.03f, 0.96f);
}
DeedResult Region::approach(int32_t band, Manner how) {
  sync(); if (how >= Manner::Count) return {false, ""}; const std::string no = approachRefusal(band, how); if (!no.empty()) return {false, no};
  const Band was = *wilds_->find(band); const Kin k = kinOf(was.kind); const int mins = huntMinutes(band, Way::Stalk); Town& c = at(player_);
  if (how == Manner::Bait) { Household& h = c.houseOf(c.P(c.player_)); float& first = h.pantry[static_cast<int>(breed(k).meat ? Good::Meat : Good::Vegetables)]; float& other = h.pantry[static_cast<int>(breed(k).meat ? Good::Fish : Good::Grain)]; (first >= 2 ? first : other) -= 2; }
  leaveTown(); advance(mins * 3 / 5); std::string s; bool won = false, roped = false, ok = false; int mauled = -1;
  { const Band* b = wilds_->find(band); const float odds = approachOdds(band, how), safe = breed(k).risk; Keeper g(*this); Wooing* q = nullptr; for (Wooing& o : kept_->wooed) if (o.band == band) q = &o; if (!q) { kept_->wooed.push_back({band, 0, 0}); q = &kept_->wooed.back(); } q->day = static_cast<int32_t>(now_ / kDay);
    if (!b) s = "You find the place, but they have gone.";
    else if (g.d.chance(odds)) {
      ok = true; wilds_->craft = std::min(100.0f, wilds_->craft + 0.8f);
      if (how == Manner::Rope) { won = roped = true; s = "It takes the rest of the day, and some of your skin. In the end it stands still, because it can't do anything else."; }
      else { const float got = (how == Manner::Bait ? g.d.range(15, 24) : g.d.range(10, 17)) * (b->legend >= 0 ? 0.5f : 1.0f) * (k == Kin::Serpent ? 0.6f : 1.0f); q->trust += got; won = q->trust >= kWon;
        s = won ? "One of them is waiting for you. When you turn to go home, it comes too." : q->trust < 30 ? "They see you long before you see them. You stay where you are, and for once they don't run." : q->trust < 65 ? "They know you now. One comes near enough that you can hear it breathe." : "It lets you put a hand on its neck. Only for a moment."; if (!won && was.count == 1) s = q->trust < 30 ? "It sees you long before you see it. You stay where you are, and for once it doesn't leave." : q->trust < 65 ? "It knows you now. It comes near enough that you can hear it breathe." : "It lets you put a hand on its neck. Only for a moment."; else if (won && was.count == 1) s = "It is waiting for you. When you turn to go home, it comes too."; }
    } else { q->trust = std::max(0.0f, q->trust - (how == Manner::Rope ? 40.0f : 6.0f));
      if (g.d.chance(safe * (how == Manner::Rope ? 1.3f : 0.5f))) { mauled = beastCode(was.kind, was.legend, false); float hit = g.d.range(0.15f, 0.5f); s = "You come a step too close."; harm(player_, c.player_, turned(hit)); s += " You get away bleeding."; } else s = how == Manner::Rope ? "The rope goes tight, and then it is only a rope." : "Something startles them, and they are gone."; }
    if (won) { kept_->wooed.erase(kept_->wooed.begin() + (q - kept_->wooed.data())); Animal& a = g.add(k, kPlayerSoul, player_, static_cast<int32_t>(breed(k).grown) + g.d.below(2 * kDaysPerYear)); a.trust = roped ? 15.0f : 60.0f; a.grudge = roped ? 60.0f : 0.0f; if (was.legend >= 0) a.name = wilds_->legends[ix(was.legend)]; if (!roped) a.warm = clampf(a.warm + 0.2f, -1, 1); int along = 0; for (const Animal& o : kept_->list) along += g.mine(o) && o.with; a.with = along < kFollow; a.fed = 60; for (Band& o : wilds_->bands) if (o.id == band) --o.count; }
  }
  advance(mins - mins * 3 / 5); enterTown(player_);
  { Town& t = at(player_); const Id gate = t.findPlace(PlaceKind::Gate, None); if (mauled >= 0) { const int32_t e = t.happen(Ev::Mauled, None, t.player_, gate, static_cast<float>(mauled), 1); t.witness(e, gate); } if (won) { const int32_t e = t.happen(Ev::Tamed, t.player_, None, gate, static_cast<float>(k), breed(k).risk > 0.25f ? 2 : 1); t.noteLife(t.player_, e); t.witness(e, gate); t.witness(e, t.findPlace(PlaceKind::Square, None)); const Animal* a = kept_->list.empty() ? nullptr : &kept_->list.back(); if (a && a->owner == kPlayerSoul) s += " You call it " + a->name + "."; } }
  sweepWilds(); watchPlayer(); return {ok, s};
}
std::string Region::eggRefusal(int32_t band) const {
  const Band* b = wilds_->find(band); if (!b) return "They have moved on."; if (b->kind != Beast::Gryphon) return "There is no nest."; if (player_ < 0 || outside_ || depths_->inside >= 0 || wilds_->facing >= 0) return "Set out from a town."; if (dateOf(now_).season != Season::Spring) return "They lay in spring."; if (b->count < 2) return "It lives alone.";
  if (kept_->hatches > 0) return "You have one already, and it takes all your care to keep it warm.";
  if (Keeper(const_cast<Region&>(*this)).count() >= kMost) return "You have as many animals as one person can look after.";
  const Town& c = town(player_); if (c.P(c.player_).injury > 0.4f) return "You are too badly hurt to climb."; return huntMinutes(band, Way::Stalk) > 1200 ? "That is more than a day away. Get closer first." : "";
}
float Region::eggOdds(int32_t band) const { const Band* b = wilds_->find(band); return b ? clampf(0.34f + wilds_->craft * 0.005f + (b->act == Roam::Hunt || b->act == Roam::Prowl ? 0.15f : 0.0f), 0.05f, 0.9f) : 0; }
DeedResult Region::takeEgg(int32_t band) {
  sync(); const std::string no = eggRefusal(band); if (!no.empty()) return {false, no}; const int mins = huntMinutes(band, Way::Stalk), code = beastCode(Beast::Gryphon, wilds_->find(band)->legend, false); leaveTown(); advance(mins / 2); bool got = false, hurt = false; std::string s;
  { const float odds = eggOdds(band); Keeper g(*this); if (odds <= 0) s = "The nest is empty, and has been for days."; else if (g.d.chance(odds)) { got = true; kept_->hatches = g.today() + 28; wilds_->craft = std::min(100.0f, wilds_->craft + 4); s = "You climb while they are away. The egg is as heavy as a child, and warm. You carry it down inside your coat. It will be about four weeks."; } else if (g.d.chance(0.6f)) { hurt = true; harm(player_, at(player_).player_, turned(g.d.range(0.25f, 0.6f))); s = "A shadow crosses the rock, and then it is on you. You half climb and half fall back down."; } else s = "One of them never leaves the nest. You watch until dark, and go home."; }
  advance(mins - mins / 2); enterTown(player_); if (hurt) { Town& t = at(player_); const Id gate = t.findPlace(PlaceKind::Gate, None); const int32_t e = t.happen(Ev::Mauled, None, t.player_, gate, static_cast<float>(code), 1); t.witness(e, gate); } watchPlayer(); return {got, s};
}

std::string Town::petTalk(const Person& p) const {
  if (!kept_) return "No animals. They need more time than I have.";
  const Animal *own = nullptr, *waits = nullptr; for (const Animal& a : kept_->list) { if (a.owner >= 0 && a.owner != kPlayerSoul) { const Id o = localOf(a.owner); if (o >= 0 && (o == p.id || (P(o).household >= 0 && P(o).household == p.household)) && (!own || a.kind == Kin::Dog)) own = &a; } if (a.owner == -1 && a.town == index_) waits = &a; }
  const uint64_t n = mix64(static_cast<uint64_t>(p.soul) + static_cast<uint64_t>(today() / 3)) % 3;
  if (waits && n == 0) { const Id late = localOf(waits->waits); if (late >= 0) return P(late).given + "'s dog still won't come away. I put some scraps down. It eats when it thinks nobody is looking."; }
  if (!own) return p.trait[Kindness] > 0.2f ? "I had a dog when I was small. I haven't had the heart since." : "No animals. I have enough to feed.";
  if (own->kind == Kin::Dog) return n == 1 ? "That's " + own->name + ". Don't give " + (own->female ? "her" : "him") + " anything, whatever that face tells you." : own->trust > 75 ? own->name + " knows when I'm on my way home. Gets up before I've turned the corner, they say." : own->name + " barks at everyone. It isn't you.";
  if (own->kind == Kin::Cat) return "There is a cat. " + own->name + ". We don't keep it, it just hasn't left.";
  if (own->kind == Kin::Horse) return own->name + " has more sense than most of the people who work here.";
  return "There's " + own->name + ". Finds things under the oaks that I'd walk straight past.";
}
std::string kinGroup(int code) { return a_(breed(static_cast<Kin>(clampi(code, 0, kKins - 1))).one); }

bool Region::keptSound() const {
  const Animals& w = *kept_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; const auto day = [](int32_t d) { return d > -100000000 && d < 100000000; };
  if (w.list.size() > 50000 || w.wooed.size() > 10000 || w.next < 1 || w.next > 1000000000 || !day(w.hatches) || w.hatches < 0 || !day(w.newsDay) || w.news.size() > 100000) return false;
  const auto soul = [&](int32_t s) { return s == kPlayerSoul ? player_ >= 0 : s >= 0 && s >> 20 < size() && (s & 0xfffff) < static_cast<int32_t>(town(s >> 20).people_.size()); };
  const auto here = [&](int32_t s) { if (s == kPlayerSoul) return true; const int t = homeOf(s); if (t < 0 || t >= size()) return false; const Id i = town(t).localOf(s); return i >= None && i < static_cast<Id>(town(t).people_.size()); };
  for (const Animal& a : w.list) if (a.id < 1 || a.id >= w.next || a.kind >= Kin::Count || a.town < 0 || a.town >= size() || !ok(a.bold, -1, 1) || !ok(a.warm, -1, 1) || !ok(a.trust, 0, 100) || !ok(a.fed, 0, 100) || !ok(a.skill, 0, 100) || !ok(a.grudge, 0, 100) || !ok(a.hurt, 0, 2) || !ok(a.drawn, 0, 200) || !day(a.born) || !day(a.since) || !day(a.careDay) || a.owner < -1 || a.waits < -1 || (a.owner >= 0 && (!soul(a.owner) || !here(a.owner))) || (a.owner == -1 && a.waits < 0) || (a.waits >= 0 && (!soul(a.waits) || !here(a.waits))) || (a.owner != kPlayerSoul && a.with)) return false;
  for (const Wooing& q : w.wooed) if (!ok(q.trust, 0, 200) || !day(q.day)) return false;
  return w.riding >= -1;
}

}  // namespace hz
