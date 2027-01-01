// The slow clock: weather, health, birth, marriage, death, arrivals and ambitions.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

void Town::rollWeather() {
  const Date d = dateOf(now_);
  const float mean[4] = {11, 21, 11, 0}, wetness[4] = {0.34f, 0.20f, 0.38f, 0.34f};
  int s = static_cast<int>(d.season); float k = static_cast<float>(d.dayOfSeason) / kDaysPerSeason;
  float now = mean[s], next = mean[(s + 1) % 4];
  weather_.temperature = weather_.temperature * 0.5f + 0.5f * (now + (next - now) * std::max(0.0f, k - 0.5f) + rng_.bell() * 4);
  weather_.cloud = clampf(weather_.cloud * 0.5f + rng_.unit() * 0.6f, 0, 1);
  weather_.rain = rng_.chance(wetness[s] * (0.5f + weather_.cloud)) ? rng_.range(0.2f, 1.0f) : 0;
  if (weather_.rain > 0) weather_.cloud = std::max(weather_.cloud, 0.7f);
  weather_.wind = clampf(weather_.wind * 0.4f + rng_.unit() * 0.6f, 0, 1);
  weather_.snow = weather_.temperature < 1;
  weather_.dryness = clampf(weather_.dryness + (weather_.rain > 0 ? -weather_.rain * 0.7f : weather_.temperature * 0.004f), 0, 1);
}

void Town::midnight() {
  const Date d = dateOf(now_);
  rollWeather();
  for (size_t i = 0; i < people_.size(); ++i) {
    Person& p = people_[i];
    if (p.alive && p.inTown) dailyPerson(p);
    else if (p.alive && p.away && !aging_ && ageOn(p, today()) >= 24) ++p.birthDay;
  }
  dailyHouseholds(); hearthDay(); restock(); updatePrices();
  if (d.weekday == 0) { manageBusinesses(); weeklyLife(); }
  if (d.weekday == kMarketDay) caravan();
  if (d.dayOfYear == 9) election();
  if (d.season == Season::Autumn && d.dayOfSeason == 0) {
    harvest_ = clampf(1.0f + rng_.bell() * 0.13f - (weather_.dryness > 0.8f ? 0.15f : 0.0f), 0.45f, 1.4f);
    if (harvest_ < 0.74f) failHarvest(inRegion_ ? 0.4f : 0.12f);
    else if (harvest_ > 1.2f) { int32_t e = happen(Ev::HarvestGood, None, None, findPlace(PlaceKind::Field, None), harvest_, 2); for (const Person& p : people_) if (p.business >= 0 && B(p.business).kind == BizKind::Farm) learn(P(p.id), e, None, None, 0, 0.8f); }
  }
  if (d.season == Season::Summer && d.dayOfSeason == 0 && harvest_ < 1) harvest_ = 1;
  if (d.dayOfSeason == festivalDay(d.season) - 1) gatherings_.push_back({GatherKind::Festival, meetingPlace(d.season == Season::Winter ? PlaceKind::Temple : PlaceKind::Square), now_ + kDay + hm(15), now_ + kDay + hm(21), None, None, false});
  if (d.dayOfSeason == 0) pruneEvents();
}

void Town::dailyPerson(Person& p) {
  const int day = today();
  if (!aging_ && ageOn(p, day) >= 24) ++p.birthDay;
  if (p.visitor) { p.earnedToday = 0; p.injury = std::max(0.0f, p.injury - 0.045f); return; }  // health, age and family are looked after at home
  const int a = ageOn(p, day);
  const Date d = dateOf(now_);
  // Memories fade: small things in days, great ones over years.
  for (Memory& k : p.memories) { float g = std::fabs(k.feeling); k.strength *= 0.955f + 0.040f * std::min(1.0f, g * 1.1f) + (k.firsthand ? 0.002f : 0.0f); }
  p.memories.erase(std::remove_if(p.memories.begin(), p.memories.end(), [](const Memory& k) { return k.strength < 0.05f; }), p.memories.end());
  if (day % 7 == p.id % 7) for (Rel& r : p.rels) {
    r.respect *= 0.975f; r.trust += (r.affection * 0.6f - r.trust) * 0.03f;  // reputations mend, slowly
    if (day - r.lastMetDay > 21) { r.familiarity *= 0.985f; r.affection *= 0.99f; r.attraction *= 0.97f; r.fear *= 0.97f; }
  }
  p.earnedToday = 0;
  if (p.player) { p.food = p.rest = 80; p.injury = std::max(0.0f, p.injury - 0.06f); p.health = std::min(100.0f, p.health + 3); expect(p); return; }
  if (p.business < 0 && a >= 18 && a < 64) ++p.joblessDays;
  p.unhappyDays = p.mood < -30 ? p.unhappyDays + 1 : std::max(0, p.unhappyDays - 1);
  // Birthdays that change a life.
  if (day - p.birthDay == 14 * kDaysPerYear) { p.dream = Dream::MasterCraft; }
  comeOfAge(p);
  if (day - p.birthDay == 18 * kDaysPerYear) { int32_t e = happen(Ev::CameOfAge, p.id, None, p.act.place, 0, 1); noteLife(p.id, e); chooseDream(p); }
  if (a >= 66 && p.business >= 0 && rng_.chance(0.02f)) leaveJob(p.id, Ev::Quit);
  // Sickness
  const float slow = std::max(1.0f, folkInfo(p.folk).pace);  // those who live long are ill as often in a life, not in a year
  float risk = 0.0011f / slow * (d.season == Season::Winter ? 2.0f : 1.0f) * (a > 60 ? 1.8f : a < 4 ? 1.5f : 1.0f) * (p.food < 25 ? 3.0f : 1.0f);
  if (feverUntil_ > day) { int sickNear = 0; for (Id q : houseOf(p).members) if (P(q).illness > 0.2f) ++sickNear; risk += 0.022f + 0.05f * static_cast<float>(sickNear); }
  if (p.illness <= 0 && rng_.chance(risk)) { p.illness = rng_.range(0.3f, 0.6f); happen(Ev::FellIll, p.id, None, p.act.place, 0, 0); for (Id q : houseOf(p).members) if (q != p.id) learn(P(q), nextEvent_ - 1, None, None, 0, 0.8f); }
  else if (p.illness > 0) {
    p.illness += rng_.range(-0.13f, 0.055f) + (a > 60 ? 0.022f : 0.0f) + (feverUntil_ > day ? 0.012f : 0.0f) + (60 - p.health) * 0.0004f;
    if (p.illness <= 0.02f) { p.illness = 0; happen(Ev::Recovered, p.id, None, p.act.place, 0, 0); }
    else if (p.illness > 0.95f) { p.illness = 0.95f; if (rng_.chance(0.35f)) { die(p); return; } }
  }
  p.injury = std::max(0.0f, p.injury - 0.045f);
  p.health = clampf(p.health + (p.food > 40 && p.illness <= 0 ? 0.6f : p.food < 12 ? -1.5f : -0.1f), 1, a > 60 ? 100.0f - static_cast<float>(a - 60) : 100.0f);
  // Old age
  float hazard = 0.0013f; for (int y = 25; y < a; ++y) hazard *= 1.09f;
  if (a < 25 || !aging_) hazard = 0.0006f;
  if (rng_.chance(hazard * (1.6f - p.health / 170) / kDaysPerYear / folkInfo(p.folk).pace)) { die(p); return; }
  // Children
  if (p.partner >= 0 && P(p.partner).player) { expect(p); return; }  // that is for the two of them to decide
  if (p.pregnantUntil > 0 && day >= p.pregnantUntil) giveBirth(p);
  if (p.female && p.bond == Bond::Married && p.pregnantUntil == 0 && a >= 19 && a <= 43 && !P(p.partner).female) {
    int small = 0; bool infant = false; for (Id c : p.children) if (P(c).alive) { ++small; if (day - P(c).birthDay < 400) infant = true; }
    float yearly = infant ? 0.0f : small < 2 ? 0.40f : small < 4 ? 0.20f : 0.05f;
    if (p.dream == Dream::RaiseFamily) yearly *= 1.4f;
    if (a > 36) yearly *= 0.5f;
    if (houseOf(p).coin < 30) yearly *= 0.5f;
    yearly /= slow;  // and have as many children, over longer
    if (!aging_) yearly *= 0.12f;  // nobody grows old, so few are needed
    if (rng_.chance(yearly / kDaysPerYear)) { p.pregnantUntil = day + 252; p.unbornFather = p.partner; }
  }
}

void Town::giveBirth(Person& mum) {
  Id father = mum.unbornFather, mother = mum.id;
  mum.pregnantUntil = 0; mum.unbornFather = None;
  const bool girl = rng_.chance(0.5f); const Person* dad = father >= 0 ? &P(father) : nullptr; const Folk kind = dad ? childFolk(mum.folk, dad->folk, rng_) : mum.folk; const std::string name = childFamily(kind, girl, mum, dad);
  Person& c = newPerson(girl, today(), name, kind);
  c.mother = mother; c.father = father; inheritTraits(c, &mum, father >= 0 ? &P(father) : nullptr);
  mum.children.push_back(c.id); if (father >= 0) P(father).children.push_back(c.id);
  joinHousehold(c.id, mum.household);
  Id at = houseOf(mum).home >= 0 ? houseOf(mum).home : mum.act.place;
  c.act.kind = Act::Sleep; c.act.why = Why::Night; c.act.place = at; L(at).occupants.push_back(c.id);
  scheduleWake(c, now_ + 60);
  ++births_;
  int32_t e = happen(Ev::Birth, c.id, mother, at, 0, 1); noteLife(mother, e); noteLife(c.id, e); welcomeChild(c.id, mother);
  if (father >= 0) { learn(P(father), e, None, None, 0, 1); noteLife(father, e); }
  std::vector<Id> kin = houseOf(mum).members; if (father >= 0) for (Id x : {P(father).mother, P(father).father, mum.mother, mum.father}) if (x >= 0) kin.push_back(x);
  for (Id q : kin) if (q != c.id) { learn(P(q), e, None, None, 0, 0.9f); Rel& r = rel(q, c.id); r.affection = q == mother || q == father ? 82.0f : 55.0f; r.trust = 40; r.familiarity = 80; Rel& s = rel(c.id, q); s.affection = q == mother || q == father ? 85.0f : 50.0f; s.trust = 80; s.familiarity = 80; }
}

void Town::die(Person& p) {
  const Id id = p.id; const int day = today();
  if (!p.alive) return;
  p.alive = false; p.deathDay = day; ++deaths_;
  Id grave = findPlace(PlaceKind::Graveyard, None);
  std::vector<Id>& occ = L(p.act.place).occupants; occ.erase(std::remove(occ.begin(), occ.end(), id), occ.end());
  p.alive = true; int32_t e = happen(Ev::Death, id, None, p.act.place, static_cast<float>(ageOn(p, day)), 2); p.alive = false;
  noteLife(id, e); for (Id c : p.children) noteLife(c, e); if (p.partner >= 0) noteLife(p.partner, e);
  for (Id q : {p.mother, p.father}) if (q >= 0 && P(q).alive) noteLife(q, e);
  Household& h = houseOf(p);
  for (Person& q : people_) if (q.id != id && q.alive && q.inTown) { const Rel* r = findRel(q.id, id); if (q.household == p.household || (r && r->affection > 55)) learn(q, e, None, None, 0, 1); }
  gatherings_.erase(std::remove_if(gatherings_.begin(), gatherings_.end(), [&](const Gathering& g) { return (g.a == id || (g.b == id && g.kind != GatherKind::Trial)) && g.kind != GatherKind::Funeral; }), gatherings_.end());
  gatherings_.push_back({GatherKind::Funeral, grave, now_ - now_ % kDay + 2 * kDay + hm(10), now_ - now_ % kDay + 2 * kDay + hm(11, 30), id, None, false});
  Id widow = p.partner;
  if (p.business >= 0) leaveJob(id, Ev::Count);
  for (Business& b : businesses_) if (b.owner == id) pickHeir(b, p);
  if (widow >= 0) endBond(p, true);
  h.members.erase(std::remove(h.members.begin(), h.members.end(), id), h.members.end());
  if (h.members.empty()) {
    std::vector<Id> heirs; for (Id c : p.children) if (P(c).alive && P(c).inTown && P(c).household >= 0) heirs.push_back(c);
    if (heirs.empty()) treasury_ += h.coin; else for (Id c : heirs) houseOf(P(c)).coin += h.coin / static_cast<float>(heirs.size());
    h.coin = 0; if (h.home >= 0 && L(h.home).household == h.id) L(h.home).household = None; h.home = None;
  } else adoptOrphans(h);
  if (mayor_ == id) election();
}

void Town::adoptOrphans(Household& h) {
  const int day = today();
  for (Id m : h.members) if (ageOn(P(m), day) >= 18) return;
  std::vector<Id> kids = h.members; Id family = None; float bs = -1e9f;
  for (const Person& q : people_) {
    if (!resident(q) || q.household < 0 || q.household == h.id || ageOn(q, day) < 21 || ageOn(q, day) > 68) continue;
    float s = q.trait[Kindness] * 30 - static_cast<float>(houseOf(q).members.size()) * 8 + std::min(houseOf(q).coin, 400.0f) * 0.05f + (q.bond == Bond::Married ? 12.0f : 0.0f);
    for (Id k : kids) { if (related(q, P(k))) s += 60; const Rel* r = findRel(q.id, k); if (r) s += r->affection * 0.3f; }
    if (s > bs) { bs = s; family = q.household; }
  }
  if (family < 0) return;
  for (Id k : kids) joinHousehold(k, family);
  for (Id k : kids) for (Id q : households_[static_cast<size_t>(family)].members) if (q != k) { Rel& r = rel(q, k); r.affection = std::max(r.affection, 38.0f); r.familiarity = 60; Rel& s = rel(k, q); s.affection = std::max(s.affection, 28.0f); s.familiarity = 60; }
}

void Town::wed(Person& a, Person& b) {
  a.bond = b.bond = Bond::Married; a.bondDay = b.bondDay = today(); ++weddings_;
  int32_t e = happen(Ev::Wedding, a.id, b.id, a.act.place, 0, 2); noteLife(a.id, e); noteLife(b.id, e);
  witness(e, meetingPlace(PlaceKind::Temple));
  if (bretonnian(a.folk) && bretonnian(b.folk)) { if (a.female) a.family = b.family; else if (b.female) b.family = a.family; }  a.house = static_cast<int16_t>(familyIndex(a.family)); b.house = static_cast<int16_t>(familyIndex(b.family));  // custom here; born keeps the old name
  if (a.household == b.household) return;
  // Live wherever there is room: a home of their own if one stands empty.
  auto dependants = [&](Person& p) { std::vector<Id> v{p.id}; for (Id c : p.children) if (P(c).alive && P(c).household == p.household && ageOn(P(c), today()) < 18) v.push_back(c); return v; };
  std::vector<Id> all = dependants(a), more = dependants(b); all.insert(all.end(), more.begin(), more.end());
  auto alone = [&](Person& p) { return houseOf(p).home >= 0 && dependants(p).size() == houseOf(p).members.size(); };
  Id to = alone(a) ? a.household : alone(b) ? b.household : None;
  if (to < 0) { Id home = findHome(static_cast<int>(all.size())); if (home >= 0) to = newHousehold(home, 0); }
  if (to < 0) to = houseOf(a).members.size() <= houseOf(b).members.size() ? a.household : b.household;
  for (Id p : all) joinHousehold(p, to);
}

void Town::moveOut(Person& p) {
  Id home = findHome(1); Id hh = newHousehold(home, 0);
  joinHousehold(p.id, hh);
}

void Town::rehome(Household& h) {
  if (h.members.size() == 1 && P(h.members[0]).player) return;
  Id old = h.home; Id n = findHome(static_cast<int>(h.members.size()));
  if (old >= 0 && L(old).household == h.id) L(old).household = None;
  h.home = n;
  if (n >= 0) L(n).household = h.id;
}

void Town::holdGatherings() {
  for (size_t i = 0; i < gatherings_.size(); ++i) {
    Gathering g = gatherings_[i];
    if (now_ == g.start - 30) for (Person& p : people_) if (p.alive && p.inTown && !p.player && p.act.kind != Act::Sleep && (g.kind == GatherKind::Festival || p.id == g.a || p.id == g.b || (g.kind == GatherKind::Meeting && p.faction == g.power) || (g.kind == GatherKind::Trial && trialPull(p, g) > 0))) { if (g.kind == GatherKind::Trial && p.id == g.a) scheduleWake(p, std::max(now_ + 10, p.arriveT)); else interrupt(p, 1 + p.id % 15); }
    if (!g.held && now_ >= g.start + 15) {
      gatherings_[i].held = true;
      if (g.kind == GatherKind::Wedding && g.a >= 0 && g.b >= 0 && P(g.a).alive && P(g.b).alive && P(g.a).partner == g.b) { if (P(g.a).player || P(g.b).player) playerWeds(g); else if (!ringCracks(g)) wed(P(g.a), P(g.b)); }
      if (g.kind == GatherKind::Naming && P(g.a).alive) { const int32_t e = happen(Ev::Named, g.a, g.b, g.place, 0, 0); noteLife(g.a, e); witness(e, g.place); }
      if (g.kind != GatherKind::Festival && g.kind != GatherKind::Meeting && g.kind != GatherKind::Trial) headCount(g);
      if (g.kind == GatherKind::Festival) { int32_t e = happen(Ev::Festival, None, None, g.place, 0, 2); witness(e, g.place); }
    }
  }
  gatherings_.erase(std::remove_if(gatherings_.begin(), gatherings_.end(), [&](const Gathering& g) { return now_ > g.end; }), gatherings_.end());
}

void Town::weeklyLife() {
  const int day = today();
  int homesFree = 0, open = 0, idle = 0;
  for (const Place& pl : places_) if (pl.kind == PlaceKind::House && pl.usable() && pl.household < 0 && !pl.yours) ++homesFree;
  for (const Business& b : businesses_) if (b.open) open += std::max(0, b.slots - static_cast<int>(b.staff.size()));
  const size_t n = people_.size();
  for (size_t i = 0; i < n; ++i) {
    Person& p = people_[i];
    if (!resident(p)) continue;
    const int a = ageOn(p, day);
    if (a >= 18 && a < 60 && p.business < 0) ++idle;
    // Courtship ripens into betrothal, then a wedding on a rest day.
    if (p.partner >= 0 && P(p.partner).player) cherish(p);
    else if (p.partner > p.id && P(p.partner).alive) {
      Person& q = P(p.partner); Rel& x = rel(p.id, q.id); Rel& y = rel(q.id, p.id);
      if (p.bond == Bond::Courting) {
        if (x.affection < 12 || y.affection < 12 || (day - p.bondDay > 200 && rng_.chance(0.1f))) endBond(p, false);
        else if (day - p.bondDay > 40 && x.affection > 48 && y.affection > 48 && !q.player && rng_.chance(0.4f)) {
          p.bond = q.bond = Bond::Betrothed; p.bondDay = q.bondDay = day;
          int32_t e = happen(Ev::Betrothal, p.id, q.id, p.act.place, 0, 2); noteLife(p.id, e); noteLife(q.id, e);
          Minute start = now_ - now_ % kDay + 13 * kDay + hm(13);  // midnight of weekday 0, so weekday 6 next week
          gatherings_.push_back({GatherKind::Wedding, meetingPlace(PlaceKind::Temple), start, start + 180, p.id, q.id, false});
        }
      } else if (p.bond == Bond::Betrothed && day - p.bondDay > 30) { wed(p, q); }
      else if (p.bond == Bond::Married && x.affection < -38 && y.affection < -20 && rng_.chance(0.08f)) endBond(p, false);
    }
    // Grown children leave when there is somewhere to go.
    if (a >= 22 && homesFree > 3 && (p.mother >= 0 || p.father >= 0) && p.partner < 0 && p.business >= 0 && houseOf(p).members.size() > 3 && rng_.chance(0.03f)) {
      bool withParents = (p.mother >= 0 && P(p.mother).household == p.household && P(p.mother).alive) || (p.father >= 0 && P(p.father).household == p.household && P(p.father).alive);
      if (withParents) { moveOut(p); --homesFree; }
    }
    if (p.business >= 0 && B(p.business).owner != p.id && p.unhappyDays > 60 && rng_.chance(0.1f)) leaveJob(p.id, Ev::Quit);
    if ((day / 7 + p.id) % 4 == 0 && a >= 18) checkDream(p);
  }
  // Households with nothing left here move on.
  for (size_t i = 0; i < households_.size(); ++i) {
    Household& h = households_[i]; if (h.members.empty() || h.guest) continue;
    int adults = 0, jobless = 0, sad = 0; bool pl = false;
    for (Id m : h.members) { const Person& p = P(m); pl |= p.player || p.away; if (ageOn(p, day) < 18) continue; ++adults; if (p.joblessDays > 150) ++jobless; if (p.unhappyDays > 70 || p.homelessDays > 60) ++sad; }
    if (!pl && adults > 0 && ((!founder_ && jobless == adults && h.coin < 60) || sad == adults) && rng_.chance(0.12f)) emigrate(h.id);
  }
  if (!founder_ && homesFree > 2 && open > (kind_ == SiteKind::Village ? 2 : 4) && static_cast<float>(idle) < 25 * scale_ && rng_.chance(inRegion_ ? 0.2f : 0.5f)) immigrate(1);  // within a region most newcomers come from the other settlements
  // Builders: repairs first, then new homes on empty plots.
  int crew = 0; for (const Business& b : businesses_) if (b.kind == BizKind::Builder && b.open) crew += static_cast<int>(b.staff.size());
  for (Place& pl : places_) if (pl.built && pl.damage > 0 && pl.fire <= 0 && crew > 0 && treasury_ > 200) { float fix = std::min(pl.damage, 0.05f * static_cast<float>(crew)); pl.damage -= fix; treasury_ -= fix * 400; --crew; }
  if (!founder_ && raising_ < 0 && homesFree <= 3 && crew > 1 && treasury_ > 1500 * scale_ && rng_.chance(0.12f))
    for (Place& pl : places_) if (!pl.built && !pl.yours && pl.kind == PlaceKind::House) { pl.built = true; treasury_ -= 500; int32_t e = happen(Ev::HouseBuilt, None, None, pl.id, 0, 1); (void)e; break; }
}

void Town::immigrate(int count) {
  Id gate = findPlace(PlaceKind::Gate, None);
  for (int c = 0; c < count; ++c) {
    static const char* const fams[] = {"Vale", "Ostrander", "Teague", "Morrow", "Lindqvist", "Haddon", "Corvane", "Bellamy", "Strand", "Yarrow", "Kessel", "Drummond", "Oakes", "Pellan", "Sorrow", "Whitlock"};
    std::string fam = fams[rng_.below(16)];
    const int day = today(); std::vector<Id> g;
    Folk first = pickFolk(rng_); auto grown = [&](bool f) { const Folk k_ = g.empty() ? first : matchFolk(first, rng_); int born = day - daysLivedAt(k_, rng_.between(20, 36)); born -= rng_.below(kDaysPerYear); const std::string name = bretonnian(k_) ? fam : !g.empty() && k_ == first && folkInfo(k_).shares ? P(g[0]).family : orcName(folkFamily(k_, rng_), f); Person& p = newPerson(f, born, name, k_); int k = rng_.below(kBizKinds); p.skill[k] = rng_.range(15, 60); g.push_back(p.id); return p.id; };
    Id a = grown(rng_.chance(0.5f));
    if (rng_.chance(0.45f)) {
      Id b = grown(!P(a).female); P(a).partner = b; P(b).partner = a; P(a).bond = P(b).bond = Bond::Married; P(a).bondDay = P(b).bondDay = day - 700;
      for (Id q : {a, b}) (P(q).female ? P(q).likesMen : P(q).likesWomen) = true;
      if (rng_.chance(0.6f)) { const bool girl = rng_.chance(0.5f); Id m = P(a).female ? a : b, f = m == a ? b : a; const Folk kind = childFolk(P(m).folk, P(f).folk, rng_); const std::string name = childFamily(kind, girl, P(m), &P(f)); const int born = day - rng_.between(1, 6) * kDaysPerYear; Person& k = newPerson(girl, born, name, kind); k.mother = m; k.father = f; inheritTraits(k, &P(m), &P(f)); P(m).children.push_back(k.id); P(f).children.push_back(k.id); g.push_back(k.id); }
    }
    Id hh = newHousehold(findHome(static_cast<int>(g.size())), rng_.range(60, 260));
    int32_t e = 0;
    for (Id i : g) {
      Person& p = P(i); joinHousehold(i, hh); chooseDream(p); p.act = {}; p.act.place = gate; L(gate).occupants.push_back(i); ++arrivals_;
      scheduleWake(p, now_ + 420 + rng_.below(60));
      for (Id j : g) if (j != i) { Rel& r = rel(i, j); r.affection = 65; r.trust = 60; r.familiarity = 90; }
    }
    e = happen(Ev::Arrived, g[0], g.size() > 1 ? g[1] : None, gate, 0, 1); for (Id i : g) noteLife(i, e);
  }
}

// Within a region, families that leave go somewhere, so the region decides where and when.
void Town::emigrate(Id household) {
  if (!inRegion_) { leaveTown(household, ""); return; }
  for (Id i : leaving_) if (i == household) return;
  leaving_.push_back(household);
}

void Town::leaveTown(Id household, const std::string& to) {
  Household& h = households_[static_cast<size_t>(household)];
  std::vector<Id> all = h.members;
  int32_t e = happen(Ev::Left, all[0], None, findPlace(PlaceKind::Gate, None), static_cast<float>(all.size()), 1);
  if (!to.empty()) events_.back().tale = fullName(all[0]) + (all.size() > 1 ? " and family" : "") + " left " + name_ + " to live in " + to;
  for (Id i : all) {
    Person& p = P(i); noteLife(i, e);
    if (p.partner >= 0 && P(p.partner).household != household) endBond(p, false);
    for (const Rel& r : std::vector<Rel>(p.rels)) if (P(r.other).household != household) { const Rel* back = findRel(r.other, i); if (back && back->affection > 30) learn(P(r.other), e, None, None, 0, 0.8f); }
    leaveJob(i, Ev::Count);
    for (Business& b : businesses_) if (b.owner == i) pickHeir(b, p);
    std::vector<Id>& occ = L(p.act.place).occupants; occ.erase(std::remove(occ.begin(), occ.end(), i), occ.end());
    p.inTown = p.away = false; ++departures_;
    if (mayor_ == i) mayor_ = None;
  }
  for (Id i : all) { P(i).household = None; P(i).memories.clear(); }
  h.members.clear(); if (h.home >= 0 && L(h.home).household == h.id) L(h.home).household = None; h.home = None; h.coin = 0;
  if (mayor_ < 0) election();
}

void Town::election() {
  if (founder_) return;  // they already have somebody who decides
  Id best = None; float bs = -1e9f;
  std::vector<float> votes(people_.size(), 0);
  for (const Person& p : people_) if (p.alive && p.inTown && !p.visitor && ageOn(p, today()) >= 18) for (const Rel& r : p.rels) votes[static_cast<size_t>(r.other)] += r.respect + r.trust * 0.5f;
  for (const Person& p : people_) {
    int a = ageOn(p, today()); if (!resident(p) || a < 30 || a > 74) continue;
    float s = votes[static_cast<size_t>(p.id)] * (1 + 0.3f * p.trait[Ambition]) + (p.id == mayor_ ? 250.0f : 0.0f) + (p.dream == Dream::BeRespected ? 200.0f : 0.0f);
    if (powers_ && p.faction >= 0) s += powers_->list[static_cast<size_t>(p.faction)].hold[static_cast<size_t>(index_)] * 4 * scale_ + opinion(p.faction) * 1.5f * scale_;  // and they turn out the vote
    if (s > bs) { bs = s; best = p.id; }
  }
  if (best < 0) return;
  bool changed = best != mayor_; mayor_ = best;
  for (Business& b : businesses_) if (b.kind == BizKind::Hall) {
    if (P(best).business != b.id) {
      if (static_cast<int>(b.staff.size()) >= b.slots) leaveJob(b.staff.back(), Ev::Quit);
      hire(best, b.id);
    }
    b.owner = best;
  }
  if (changed) { int32_t e = happen(Ev::Elected, best, None, findPlace(PlaceKind::Hall, None), 0, 2); noteLife(best, e); }
}

void Town::checkDream(Person& p) {
  bool done = false; const Household& h = houseOf(p);
  switch (p.dream) {
    case Dream::OwnBusiness: for (const Business& b : businesses_) done |= b.owner == p.id && !b.civic; break;
    case Dream::FindLove: done = p.bond == Bond::Married; break;
    case Dream::RaiseFamily: done = p.children.size() >= 2; break;
    case Dream::MasterCraft: if (p.business >= 0 && p.skill[static_cast<int>(B(p.business).kind)] >= 84) { done = true; int32_t e = happen(Ev::Mastery, p.id, None, B(p.business).place, 0, 1); noteLife(p.id, e); } break;
    case Dream::Wealth: done = h.coin > 1100; break;
    case Dream::SeeWorld: if (p.partner < 0 && h.members.size() == 1 && h.coin > 150 && rng_.chance(0.05f)) { emigrate(h.id); return; } if (ageOn(p, today()) > 40) chooseDream(p); break;
    case Dream::BeRespected: { float s = 0; int n = 0; for (const Rel& r : p.rels) if (const Rel* back = findRel(r.other, p.id)) { s += back->respect; ++n; } done = mayor_ == p.id || (ageOn(p, today()) > 32 && n > 12 && s / static_cast<float>(n) > 14); break; }
    case Dream::QuietLife: done = today() - p.dreamDay > 3 * kDaysPerYear && p.mood > 25; break;
    default: break;
  }
  if (!done) { if (today() - p.dreamDay > 8 * kDaysPerYear && rng_.chance(0.05f)) chooseDream(p); return; }
  int32_t e = happen(Ev::DreamCameTrue, p.id, None, p.act.place, static_cast<float>(p.dream), 1); noteLife(p.id, e);
  Dream was = p.dream; for (int i = 0; i < 4 && p.dream == was; ++i) chooseDream(p);
}

// Drop small events that nobody remembers any more.
void Town::pruneEvents() {
  std::vector<int32_t> keep;
  for (const Person& p : people_) { if (p.alive) for (const Memory& k : p.memories) keep.push_back(k.event); for (const LifeNote& l : p.life) keep.push_back(l.event); if (p.wantedFor >= 0) keep.push_back(p.wantedFor); }
  std::sort(keep.begin(), keep.end());
  const Minute old = now_ - 90 * static_cast<Minute>(kDay);
  events_.erase(std::remove_if(events_.begin(), events_.end(), [&](const Event& e) { return e.weight == 0 && e.t < old && !std::binary_search(keep.begin(), keep.end(), e.id); }), events_.end());
  indexEvents();
}

}  // namespace hz
