// The founding population: families with a past, homes, jobs, friends and grudges.
#include "horizon/town.h"
#include <algorithm>

namespace hz {
namespace {
const char* kWomen[] = {"Maren","Isolde","Tamsin","Wren","Elspeth","Brida","Oriel","Sunniva","Hazel","Linnet","Greta","Ysolt","Petra","Runa","Avice","Merrin","Thea","Odila","Sefa","Corin","Fenna","Edda","Liesel","Rowena","Saskia","Ismay","Tilda","Juna","Hesper","Alys","Bryony","Nerys","Dagny","Ottoline","Marsa","Kestrel","Ilse","Verity","Sorrel","Emmeline","Rhosyn","Hild","Aveline","Una","Pella","Gisela","Morwen","Tansy","Eira","Lorna","Signe","Catrin","Dorrit","Jessamy","Averil","Nell","Rosamund","Freya","Myrtle","Ebba"};
const char* kMen[] = {"Aldric","Corwin","Joss","Bram","Edric","Hollis","Tobin","Garrick","Anselm","Osric","Perrin","Wystan","Hal","Torvin","Leofric","Dunstan","Emric","Rafe","Sorley","Gareth","Milo","Ulric","Cuthbert","Finn","Oswin","Jorah","Barnaby","Eskil","Lorcan","Tam","Hadrian","Roald","Alden","Kit","Wendel","Stellan","Bertram","Ivo","Godwin","Rurik","Cedd","Simeon","Orrin","Marlow","Fabian","Hewin","Alaric","Dorian","Niall","Gunnar","Piers","Ansgar","Thane","Colm","Ellis","Warrick","Jarl","Edmund","Silas","Audun"};
const char* kFamilies[] = {"Ashdown","Merrow","Thistlewood","Harrowgate","Penhallow","Brackwater","Fairweather","Oakhart","Stonebridge","Larkspur","Wainwright","Greymoor","Holloway","Tarn","Underhill","Coldwell","Marsh","Redfern","Hawthorne","Quill","Longacre","Briarley","Fenwick","Saltmarsh","Winterbourne","Copperfield","Amberley","Dunmore","Hearthstone","Rook","Applegarth","Farrow","Millward","Sedge","Thorne","Bellweather","Greenhollow","Swift","Pike","Kettleby","Wolde","Barrow","Lockhart","Meadows","Starling","Cobb","Ravenscar","Tolliver","Wick","Elderby"};
const char* kTownA[] = {"Mill","Thorn","Ash","Wether","Hollow","Elder","Stone","Marrow","Bright","Fern","Oaken","Raven","Willow","Amber","Hearth","Lark"};
const char* kTownB[] = {"ford","mere","wick","stead","brook","haven","bury","dale","combe","ferry"};
const char* kTavern[] = {"The Drowned Lantern","The Gilded Heron","The Crooked Plough","The Sleeping Bear","The Salt and Sparrow","The Last Candle","The Merry Badger","The Antlered Crown"};
template <size_t N> const char* any(const char* (&a)[N], Rng& r) { return a[r.below(static_cast<int>(N))]; }
}  // namespace

int familyIndex(const std::string& f) { for (int i = 0; i < kHouses; ++i) if (f == kFamilies[i]) return i; return -1; }
const char* familyName(int i) { return kFamilies[i]; }
const char* givenName(bool female, Rng& r) { return female ? any(kWomen, r) : any(kMen, r); }

Person& Town::newPerson(bool female, int birthDay, const std::string& family, Folk folk) {
  people_.emplace_back();
  Person& p = people_.back();
  p.id = static_cast<Id>(people_.size()) - 1;
  p.soul = (static_cast<int32_t>(index_) << 20) | p.id; p.livesIn = index_;
  p.female = female; p.folk = folk; p.birthDay = birthDay; p.family = p.born = family; p.house = static_cast<int16_t>(familyIndex(family));
  for (int tries = 0; tries < 12; ++tries) {  // avoid two living people with one name
    p.given = folkGiven(folk, female, rng_);
    bool clash = false;
    for (const Person& q : people_) if (q.id != p.id && q.alive && q.given == p.given && (q.family == p.family || tries < 6)) { clash = true; break; }
    if (!clash) break;
  }
  p.hair = static_cast<uint8_t>(rng_.below(6)); p.build = static_cast<uint8_t>(rng_.below(4));
  p.god = static_cast<uint8_t>(patron());
  p.hobby = static_cast<Hobby>(rng_.below(static_cast<int>(Hobby::Count)));
  float o = rng_.unit();
  p.likesMen = female ? o < 0.93f : o > 0.93f || o < 0.03f;
  p.likesWomen = female ? o > 0.90f : o < 0.96f;
  for (float& t : p.trait) t = clampf(rng_.bell() * 0.48f, -1, 1);
  p.food = rng_.range(60, 95); p.rest = rng_.range(60, 95); p.social = rng_.range(40, 80); p.joy = rng_.range(40, 80); p.faith = rng_.range(40, 80);
  p.settledT = p.arriveT = p.departT = now_; p.endT = now_ + 1;
  return p;
}

void Town::inheritTraits(Person& c, const Person* m, const Person* f) {
  for (int i = 0; i < TraitCount; ++i) {
    float base = 0; int n = 0;
    if (m) { base += m->trait[i]; ++n; }
    if (f) { base += f->trait[i]; ++n; }
    if (n) c.trait[i] = clampf(base / static_cast<float>(n) * 0.55f + rng_.bell() * 0.40f, -1, 1);
  }
  if (m || f) { const Person& g = m && (!f || rng_.chance(0.6f)) ? *m : *f; c.god = static_cast<uint8_t>(shownGod(g)); }  // children are taught what their parents say, not what they do
  if (m && f) c.hair = rng_.chance(0.5f) ? m->hair : f->hair;
}

Id Town::newHousehold(Id home, float coin) {
  households_.emplace_back();
  Household& h = households_.back();
  h.id = static_cast<Id>(households_.size()) - 1; h.home = home; h.coin = coin;
  h.pantry[static_cast<int>(Good::Bread)] = 6; h.pantry[static_cast<int>(Good::Vegetables)] = 6; h.pantry[static_cast<int>(Good::Wood)] = 12;
  h.clothesWear = rng_.range(0, 60); h.toolWear = rng_.range(0, 60); h.furnitureWear = rng_.range(0, 80);
  if (home >= 0) { L(home).household = h.id; }
  return h.id;
}

void Town::joinHousehold(Id person, Id household) {
  Person& p = P(person);
  if (p.household == household) return;
  if (p.household >= 0) {
    Household& old = houseOf(p);
    float share = old.members.size() > 1 ? 0.0f : old.coin;  // the last to leave takes the savings
    if (old.members.size() > 1 && ageOn(p, today()) >= 18) share = old.coin / static_cast<float>(old.members.size()) * 0.6f;
    old.members.erase(std::remove(old.members.begin(), old.members.end(), person), old.members.end());
    old.coin -= share;
    if (household >= 0) households_[static_cast<size_t>(household)].coin += share; else treasury_ += share;
    if (old.members.empty()) {
      if (old.home >= 0 && L(old.home).household == old.id) L(old.home).household = None;
      if (household >= 0) for (int g = 0; g < kGoods; ++g) households_[static_cast<size_t>(household)].pantry[g] += old.pantry[g];
      old.home = None; for (float& g : old.pantry) g = 0;
    }
  }
  p.household = household;
  if (household >= 0) households_[static_cast<size_t>(household)].members.push_back(person);
}

Id Town::findHome(int size) const {
  Id best = None; int bestFit = 1 << 20;
  for (const Place& pl : places_) {
    if (pl.kind != PlaceKind::House || !pl.usable() || pl.household >= 0 || pl.yours) continue;
    int cap = pl.tw * pl.th >= 16 ? 6 : 4, fit = std::abs(cap - size) * 100 + (cap < size ? 1000 : 0);
    if (fit < bestFit) { bestFit = fit; best = pl.id; }
  }
  return best;
}

void Town::chooseDream(Person& p) {
  float w[static_cast<int>(Dream::Count)] = {};
  auto t = [&](Trait k) { return p.trait[k]; };
  int a = ageOn(p, today());
  bool owner = p.business >= 0 && B(p.business).owner == p.id;
  w[0] = owner || a > 55 ? 0 : 1 + 1.8f * t(Ambition) + t(Courage) * 0.5f;
  w[1] = p.partner >= 0 || (!p.likesMen && !p.likesWomen) ? 0 : (a < 45 ? 1.8f : 0.6f);
  w[2] = a < 40 && p.children.size() < 3 ? 0.9f + t(Kindness) : 0;
  w[3] = p.business >= 0 && p.skill[static_cast<int>(B(p.business).kind)] < 80 ? 0.9f + t(Diligence) * 1.2f : 0.2f;
  w[4] = 0.5f + t(Ambition) - t(Kindness) * 0.5f;
  w[5] = a < 35 ? 0.3f + t(Openness) * 0.8f : 0;
  w[6] = 0.5f + t(Ambition) * 0.8f + t(Sociability) * 0.8f;
  w[7] = 0.8f - t(Ambition) + (a > 55 ? 1.2f : 0);
  float sum = 0; for (float& x : w) { x = std::max(0.0f, x); sum += x; }
  float r = rng_.unit() * sum; int k = 0;
  while (k < static_cast<int>(Dream::Count) - 1 && r >= w[k]) r -= w[k++];
  p.dream = static_cast<Dream>(k); p.dreamDay = today();
}

Id Town::findPlace(PlaceKind k, Id near) const {
  Id best = None; int bestD = 1 << 20;
  for (Id i : byKind_[static_cast<size_t>(k)]) {
    const Place& pl = L(i);
    if ((!pl.outdoor && !pl.usable())) continue;
    int d = near >= 0 ? reach(near, pl.id) : 0;
    if (d < bestD) { bestD = d; best = pl.id; }
  }
  return best;
}

void Town::populate(int population) {
  Rng& r = rng_;
  // Businesses first, so that there is work to give people.
  int taverns = r.below(8);
  for (size_t i = 0; i < places_.size(); ++i) {
    if (static_cast<int>(places_[i].kind) >= kBizKinds) continue;
    setupBusiness(static_cast<Id>(i));
    if (places_[i].kind == PlaceKind::Tavern) places_[i].name = kTavern[(taverns++) % 8];
  }
  int day = today(), families = 0;
  std::vector<int> order; for (int i = 0; i < 50; ++i) order.push_back(i);
  for (size_t i = order.size() - 1; i > 0; --i) std::swap(order[i], order[static_cast<size_t>(r.below(static_cast<int>(i) + 1))]);
  auto bornAt = [&](int years, Folk f) { return day - daysLivedAt(f, years) - r.below(years < 18 ? kDaysPerYear : static_cast<int>(static_cast<float>(kDaysPerYear) * folkInfo(f).pace * 0.98f)); };
  auto called = [&](Folk f, const std::string& old) { return bretonnian(f) ? old : folkFamily(f, r); };
  std::vector<Id> elders;
  while (static_cast<int>(people_.size()) < population) {
    std::string fam = kFamilies[order[static_cast<size_t>(families++ % 50)]];
    float kind = r.unit();
    size_t first = people_.size();
    if (kind < 0.68f) {  // a couple, usually with children
      int a = r.between(22, 62);
      const Folk hers = pickFolk(r), his = matchFolk(hers, r); const std::string her = called(hers, fam), name = bretonnian(his) && bretonnian(hers) ? fam : folkInfo(his).shares && his == hers ? her : called(his, kFamilies[r.below(50)]);
      Id x = newPerson(true, bornAt(a, hers), her, hers).id; const int b = std::max(20, a + r.between(-4, 6)); Id y = newPerson(false, bornAt(b, his), name, his).id;
      if (r.chance(0.06f)) {  // same-sex couples raise children who lost their parents
        Person& q = P(y); q.female = P(x).female = r.chance(0.5f);
        q.given = folkGiven(q.folk, q.female, r); P(x).given = folkGiven(P(x).folk, P(x).female, r);
        for (Id i : {x, y}) { P(i).likesMen = !P(i).female; P(i).likesWomen = P(i).female; }
      } else { P(x).likesMen = true; P(y).likesWomen = true; }
      { const std::string was = kFamilies[r.below(50)]; if (bretonnian(hers)) P(x).born = was; }
      P(x).partner = y; P(y).partner = x; P(x).bond = P(y).bond = Bond::Married;
      P(x).bondDay = P(y).bondDay = day - (a - 20) * kDaysPerYear;
      int kids = a < 25 ? r.below(2) : r.between(0, 4);
      for (int c = 0; c < kids; ++c) {
        int ca = r.between(0, a - 20);
        if (ca > 19) continue;  // grown and gone to other homes
        const bool girl = r.chance(0.5f); const Folk kind_of = childFolk(hers, his, r); const std::string theirs = childFamily(kind_of, girl, P(x), &P(y)); Person& ch = newPerson(girl, bornAt(ca, kind_of), theirs, kind_of);
        ch.mother = x; ch.father = y; inheritTraits(ch, &P(x), &P(y));
        P(x).children.push_back(ch.id); P(y).children.push_back(ch.id);
      }
    } else if (kind < 0.80f) {  // someone old, living alone
      const bool woman = r.chance(0.55f); const Folk f = pickFolk(r); const std::string name = called(f, fam); Person& e = newPerson(woman, bornAt(r.between(63, 80), f), name, f); elders.push_back(e.id);
    } else {  // young adults, alone or sharing with a sibling
      int n = r.between(1, 2);
      const Folk f = pickFolk(r); const std::string name = called(f, fam);
      for (int i = 0; i < n; ++i) { const bool woman = r.chance(0.5f); const std::string own = i > 0 && !folkInfo(f).shares ? folkFamily(f, r) : name; newPerson(woman, bornAt(r.between(18, 34), f), own, f); }
    }
    int size = static_cast<int>(people_.size() - first);
    Id home = findHome(size);
    Id hh = newHousehold(home, r.range(60, 420));
    for (size_t i = first; i < people_.size(); ++i) joinHousehold(static_cast<Id>(i), hh);
  }
  for (Person& p : people_) if (p.folk == Folk::Orc) p.family = p.born = orcName(p.family, p.female);
  // Some elders are parents of the middle generation.
  for (Person& p : people_) {
    int a = ageOn(p, day);
    if (a < 25 || a > 45 || p.mother >= 0 || p.father >= 0 || elders.empty() || !r.chance(0.4f)) continue;
    Id e = elders[static_cast<size_t>(r.below(static_cast<int>(elders.size())))];
    if (ageOn(P(e), day) - a < 20 || P(e).children.size() > 4 || !couldBeParent(P(e).folk, p.folk) || p.birthDay - P(e).birthDay < 19 * kDaysPerYear || (p.folk == Folk::Orc && P(e).female)) continue;
    if (p.partner >= 0 && (p.partner == e || P(p.partner).mother == e || P(p.partner).father == e)) continue;
    (P(e).female ? p.mother : p.father) = e; P(e).children.push_back(p.id); inheritTraits(p, &P(e), nullptr);
  }
  // Craft, then work.
  for (Person& p : people_) {
    int a = ageOn(p, day);
    if (a < 14) continue;
    int craft = r.below(kBizKinds); if (!bretonnian(p.folk) && r.chance(0.55f)) craft = static_cast<int>(folkInfo(p.folk).craft[r.below(2)]);
    p.skill[craft] = clampf(static_cast<float>(a - 14) * r.range(1.0f, 2.4f) + 8, 5, 92);
    const int second = r.below(kBizKinds); p.skill[second] += r.range(3, 25);
  }
  for (int pass = 0; pass < 2; ++pass)
    for (Business& b : businesses_) {
      while (static_cast<int>(b.staff.size()) < b.slots) {
        Id best = None; float bs = -1;
        for (const Person& p : people_) {
          int a = ageOn(p, day);
          if (p.business >= 0 || a < 14 || a > 67) continue;
          float s = p.skill[static_cast<int>(b.kind)] + r.range(0, 18) - (a > 62 ? 25 : 0) - (a < 18 ? 12 : 0);
          if (b.kind == BizKind::Watch) s += p.trait[Courage] * 20;
          if (b.kind == BizKind::Temple) s += p.trait[Kindness] * 20;
          if (b.kind == BizKind::School) s += p.trait[Openness] * 20;
          if (s > bs) { bs = s; best = p.id; }
        }
        if (best < 0) break;
        hire(best, b.id);
        P(best).jobDay = day - r.below(1500);
        if (pass == 0 && b.staff.size() * 5 >= static_cast<size_t>(b.slots) * 4) break;
      }
      if (b.owner < 0 && !b.staff.empty()) {
        Id boss = b.staff[0];
        for (Id s : b.staff) if (ageOn(P(s), day) >= 20 && P(s).skill[static_cast<int>(b.kind)] > P(boss).skill[static_cast<int>(b.kind)]) boss = s;
        if (ageOn(P(boss), day) >= 18) { b.owner = boss; if (!b.civic) houseOf(P(boss)).coin += r.range(150, 500); }
      }
    }
  int temples = 0, mines = 0;
  for (Business& b : businesses_) {
    if (b.kind == BizKind::Hall) mayor_ = b.owner;
    Place& pl = L(b.place);
    if (!pl.name.empty()) { b.name = pl.name; continue; }
    std::string who = b.owner >= 0 ? P(b.owner).family + "'s " : "The ";
    switch (b.kind) {
      case BizKind::Temple: b.name = std::string("Temple of ") + lore::kPair[(patron() + 3 * temples++) % lore::kPairs].title; break;
      case BizKind::Watch: b.name = "Watch House"; break;
      case BizKind::Hall: b.name = kind_ == SiteKind::City ? "High Hall" : "Town Hall"; break;
      case BizKind::School: b.name = "Schoolhouse"; break;
      case BizKind::Mine: { static const char* const m[] = {"Deepvein Mine", "Old Tom Mine", "Emberdelve Mine"}; b.name = m[mines++ % 3]; } break;
      default: b.name = who + placeKindName(b.kind); break;
    }
    pl.name = b.name;
  }
  for (Person& p : people_) { chooseDream(p); if (ageOn(p, day) >= 16) chooseGod(p); }
  if (inRegion_) {  // what the place gets through in a day, so that trade starts from something true
    const float n = static_cast<float>(people_.size()), h = static_cast<float>(households_.size());
    const std::pair<Good, float> daily[] = {{Good::Bread, n * 0.5f}, {Good::Vegetables, n * 0.3f}, {Good::Fish, n * 0.12f}, {Good::Meat, n * 0.08f}, {Good::Wood, h * 0.8f}, {Good::Clothes, n * 0.0045f}, {Good::Tools, h * 0.0056f}, {Good::Furniture, h * 0.0033f}, {Good::Medicine, n * 0.004f}, {Good::Luxury, h * 0.01f}};
    for (const auto& [g, q] : daily) demand_[static_cast<int>(g)] = std::max(demand_[static_cast<int>(g)] * 0.2f, q);
  }
  seedRelationships();
  for (Person& p : people_) if (p.female && p.bond == Bond::Married && p.partner >= 0 && !P(p.partner).female) {  // and some of the children are already on their way
    const int a = ageOn(p, today()); if (a < 19 || a > 43) continue;
    int small = 0; bool infant = false; for (Id c : p.children) { ++small; if (today() - P(c).birthDay < 400) infant = true; }
    if (!infant && r.chance((small < 2 ? 0.30f : small < 4 ? 0.15f : 0.04f) / folkInfo(p.folk).pace)) { p.pregnantUntil = today() + 1 + r.below(251); p.unbornFather = p.partner; }
  }
  if (mayor_ < 0) election();  // a village has no hall, only an elder
}

Id Town::openBusiness(Id place) {
  setupBusiness(place); Business& b = businesses_.back(); Place& pl = L(place); Id best = None; float bs = -1e9f;
  for (const Person& p : people_) {
    const int a = ageOn(p, today()); if (!resident(p) || a < 20 || a > 66 || p.jailUntilDay > today()) continue;
    if (p.business >= 0 && (B(p.business).owner == p.id || !b.civic)) continue;
    const float s = p.skill[static_cast<int>(b.kind)] + p.trait[Ambition] * 10 + (p.dream == Dream::OwnBusiness ? 20.0f : 0.0f) + (p.business >= 0 ? -30.0f : 0.0f); if (s > bs) { bs = s; best = p.id; }
  }
  switch (b.kind) {
    case BizKind::Tavern: b.name = kTavern[(seed_ >> 8) % 8]; break;
    case BizKind::Temple: b.name = std::string("Temple of ") + lore::kPair[patron()].title; break;
    case BizKind::Mine: b.name = "the new mine"; break;
    default: b.name = (best >= 0 ? P(best).family + "'s " : "The ") + std::string(placeKindName(b.kind)); break;
  }
  pl.name = b.name; if (best >= 0) { b.owner = best; hire(best, b.id); } return best;
}

void Town::seedRelationships() {
  Rng& r = rng_;
  const size_t n = people_.size();
  auto bond = [&](Id a, Id b, float aff, float trust, float fam) {
    Rel& x = rel(a, b); x.affection = clampf(aff + r.bell() * 14, -90, 98); x.trust = clampf(trust + r.bell() * 12, -90, 98);
    x.respect = clampf(aff * 0.4f + r.bell() * 15, -90, 95); x.familiarity = fam;
  };
  for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < n; ++j) {
    if (i == j) continue;
    const Person &a = people_[i], &b = people_[j]; Id x = a.id, y = b.id;
    if (a.partner == y) { bond(x, y, 66, 68, 100); rel(x, y).attraction = r.range(45, 95); }
    else if (a.mother == y || a.father == y || b.mother == x || b.father == x) bond(x, y, 68, 65, 100);
    else if (a.household == b.household || (a.mother >= 0 && a.mother == b.mother)) bond(x, y, 48, 50, 95);
  }
  for (size_t i = 0; i < n; ++i) for (size_t j = i + 1; j < n; ++j) {
    const Person &a = people_[i], &b = people_[j];
    if (a.household == b.household || related(a, b)) continue;
    int gap = std::abs(ageOn(a, today()) - ageOn(b, today()));
    float know = 0.05f;
    if (a.business >= 0 && a.business == b.business) know = 1; else if (gap < 6) know = 0.16f;
    if (reach(houseOf(a).home, houseOf(b).home) <= 1) know += 0.4f;
    if (!r.chance(know)) continue;
    float c = compat(a, b) * 55 + r.bell() * 20;
    bond(a.id, b.id, c, c * 0.7f, r.range(20, 80)); bond(b.id, a.id, c, c * 0.7f, r.range(20, 80));
  }
}

Id Town::addPlayer(const std::string& given, const std::string& family, bool quiet) {
  if (player_ >= 0) return player_;
  Person& p = newPerson(false, today() - 25 * kDaysPerYear, family);
  p.given = given; p.player = true; p.soul = kPlayerSoul;
  for (float& t : p.trait) t = 0;
  player_ = p.id;
  joinHousehold(p.id, newHousehold(None, 120));
  p.act = {}; p.act.place = findPlace(PlaceKind::Square, None);
  L(p.act.place).occupants.push_back(p.id);
  p.endT = INT64_MAX;
  if (!quiet) happen(Ev::Arrived, p.id, None, p.act.place, 0, 1);
  return player_;
}

Town::Town(const TownConfig& cfg) {
  seed_ = cfg.seed; aging_ = cfg.aging; kind_ = cfg.kind; living_ = cfg.living; index_ = static_cast<int16_t>(cfg.index); inRegion_ = cfg.inRegion; past_ = cfg.past; pace_ = clampf(cfg.walkMetresPerMinute, 4, 200);
  scale_ = clampf(static_cast<float>(cfg.population) / 330.0f, 0.25f, 4); if (!inRegion_) scale_ = 1; rng_ = Rng(cfg.seed);
  now_ = static_cast<Minute>(cfg.startYear) * kDaysPerYear * kDay + 20 * static_cast<Minute>(kDay);
  Rng nr(cfg.seed ^ 0x4e414d45ULL);
  name_ = any(kTownA, nr); name_ += any(kTownB, nr); if (!cfg.name.empty()) name_ = cfg.name;
  wakeRing_.assign(kDay, {});
  for (int g = 0; g < kGoods; ++g) price_[g] = goodInfo(static_cast<Good>(g)).base;
  treasury_ = 4000 * scale_;
  buildMap(cfg.population);
  if (cfg.empty) { treasury_ = 0; for (Place& pl : places_) if (!pl.outdoor) pl.built = false; return; }
  populate(cfg.population);
  rollWeather();
  for (Person& p : people_) {
    p.act.kind = Act::Sleep; p.act.why = Why::Night;
    p.act.place = houseOf(p).home >= 0 ? houseOf(p).home : findPlace(PlaceKind::Temple, None);
    L(p.act.place).occupants.push_back(p.id);
    int bed, up; bedtime(p, bed, up);
    scheduleWake(p, now_ + (p.business >= 0 && B(p.business).kind == BizKind::Watch ? 5 : minutesUntil(0, up)));
  }
}

}  // namespace hz
