// How people decide what to do. Each person weighs what they need, what they
// owe and what they feel like against the hour, then commits to one thing.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

void Town::advance(int minutes) {
  for (int i = 0; i < minutes; ++i) {
    ++now_;
    int m = static_cast<int>(now_ % kDay);
    if (m == 0) midnight();
    if (fires_ > 0 && now_ % 5 == 0) fireStep();
    if (m % 15 == 0 && !gatherings_.empty()) holdGatherings();
    std::vector<Id> due; due.swap(wakeRing_[static_cast<size_t>(m)]);
    for (Id id : due) wake(id);
  }
}

void Town::scheduleWake(Person& p, Minute t) {
  if (t <= now_) t = now_ + 1;
  if (t > now_ + kDay - 1) t = now_ + kDay - 1;
  p.endT = t;
  wakeRing_[static_cast<size_t>(t % kDay)].push_back(p.id);
}

void Town::interrupt(Person& p, int delay) {
  if (p.player || !p.alive || !p.inTown || p.act.kind == Act::Jail) return;
  scheduleWake(p, std::max(now_ + delay, p.arriveT));
}

void Town::wake(Id id) {
  Person& p = P(id);
  if (!p.alive || !p.inTown || p.player || p.endT != now_) return;
  settle(p);
  finishActivity(p, static_cast<int>(now_ - std::min(now_, p.arriveT)));
  if (!p.alive || !p.inTown || p.endT > now_) return;  // something in there changed their plans
  p.mood = computeMood(p);
  decide(p);
}

// Bring needs up to date with the time that has passed.
void Town::settle(Person& p) {
  float h = static_cast<float>(now_ - p.settledT) / 60.0f;
  p.settledT = now_;
  if (h <= 0) return;
  bool asleep = p.act.kind == Act::Sleep;
  p.food = clampf(p.food - h * (asleep ? 2.6f : 6.0f) * folkInfo(p.folk).hunger, 0, 100);
  p.rest = clampf(p.rest + h * (asleep ? 12.0f / folkInfo(p.folk).sleep : (p.act.kind == Act::RestSick ? 4.0f : -5.6f)), 0, 100);
  p.social = clampf(p.social - h * (asleep ? 0.6f : 2.2f) * (1 + 0.4f * p.trait[Sociability]), 0, 100);
  p.joy = clampf(p.joy - h * (asleep ? 0.0f : (p.act.kind == Act::Work ? 3.2f : 1.4f)), 0, 100);
  p.faith = clampf(p.faith - h * 0.45f, 0, 100);
}

float Town::computeMood(const Person& p) const {
  float m = -4 - 18 * p.trait[Worry] + 5 * p.trait[Sociability];
  m += (std::min(p.food, 60.0f) - 60) * 0.7f + (std::min(p.rest, 45.0f) - 45) * 0.5f;
  m += (p.social - 50) * 0.14f + (p.joy - 50) * 0.18f;
  m -= p.illness * 35 + p.injury * 25;
  float past = 0;
  for (const Memory& e : p.memories) past += e.feeling * e.strength * 26;
  m += past > 0 ? past * 34 / (past + 34) : past * 60 / (60 - past);  // no single life event decides everything
  if (p.household >= 0) {
    const Household& h = houseOf(p);
    if (h.home < 0 && !p.player && !p.visitor) m -= 18;
    if (h.coin < 10) m -= 8;
  }
  if (weather_.rain > 0.5f) m -= 3;
  return clampf(m, -100, 100);
}

void Town::bedtime(const Person& p, int& bed, int& up) const {
  int a = ageOn(p, today());
  up = hm(6, 40) - static_cast<int>(p.trait[Diligence] * 35) + p.id % 20;
  int need = a < 6 ? 660 : a < 14 ? 590 : a < 18 ? 520 : a > 65 ? 440 : 470; need = static_cast<int>(static_cast<float>(need) * folkInfo(p.folk).sleep);
  if (p.business >= 0 && a >= 14) {
    int s = p.shiftStart, e = p.shiftEnd;
    if (s >= hm(20)) { up = hm(15) + p.id % 40; bed = up - 460; return; }  // night watch
    if (e >= hm(22)) up = hm(8, 30) + p.id % 30;
    else up = std::min(up, s - 70 - (p.household >= 0 && houseOf(p).home >= 0 ? extra(houseOf(p).home, B(p.business).place) : 0));
  }
  bed = up - need; if (bed < 0) bed += kDay;
}

void Town::begin(Person& p, const Activity& a, int minutes) {
  Activity act = a;
  if (act.place < 0) act.place = p.act.place;
  Id old = p.act.place;
  if (old != act.place) {
    std::vector<Id>& o = L(old).occupants;
    o.erase(std::remove(o.begin(), o.end(), p.id), o.end());
    L(act.place).occupants.push_back(p.id);
    p.from = old; p.departT = now_; p.arriveT = now_ + travelMinutes(old, act.place);
  } else { p.from = None; p.departT = p.arriveT = now_; }
  bool same = act.kind == p.act.kind && act.place == p.act.place && (act.kind == Act::Sleep || (act.why == p.act.why && act.who == p.act.who));
  p.act = act;
  if (!same) {
    if (p.diary.size() >= 40) p.diary.erase(p.diary.begin(), p.diary.begin() + 10);
    p.diary.push_back({now_, act});
  }
  scheduleWake(p, p.arriveT + std::max(5, minutes));
}

void Town::decide(Person& p) {
  const int m = static_cast<int>(now_ % kDay), day = today(), a = ageOn(p, day);
  const Date date = dateOf(now_);
  Household& hh = houseOf(p);
  Id home = hh.home >= 0 && L(hh.home).usable() ? hh.home : None;
  const bool guest = p.visitor && p.lodging >= 0 && L(p.lodging).usable();
  Id shelter = home >= 0 ? home : guest ? p.lodging : findPlace(p.id % 3 && !p.visitor ? PlaceKind::Temple : PlaceKind::Tavern, p.act.place);
  if (shelter < 0) shelter = findPlace(PlaceKind::Tavern, p.act.place);
  if (shelter < 0) shelter = findPlace(PlaceKind::Square, p.act.place);  // under canvas
  const bool wet = weather_.rain > 0.35f, evening = m >= hm(17) && m < hm(22, 30), dayTime = m >= hm(8) && m < hm(20);
  Choice best;
  auto add = [&](Act k, Why w, Id place, int dur, float score, Id who = None, Good g = Good::Bread, int item = 0) {
    if (place < 0) return;
    score += rng_.range(-4, 4) - static_cast<float>(reach(p.act.place, place)) * 0.5f - static_cast<float>(extra(p.act.place, place)) * 0.1f;
    if (score > best.score) { best.score = score; best.minutes = dur; best.act = Activity{k, w, place, who, g, item}; }
  };

  auto sooner = [&](int dur, Id place) { const int e = place < 0 ? 0 : extra(p.act.place, place); return e > 0 ? std::max(15, dur - e) : dur; };  // a slow walk comes out of the time spent there
  // --- no choice at all
  if (p.jailUntilDay > day) for (const Gathering& g : gatherings_) if (g.kind == GatherKind::Trial && g.a == p.id && now_ >= g.start - 25 && now_ < g.end - 5 && trialPull(p, g) > 0) { begin(p, {Act::Attend, Why::Trial, g.place, g.a, Good::Bread, 0}, static_cast<int>(g.end - now_)); return; }  // brought up from the cell
  if (p.jailUntilDay > day && findPlace(PlaceKind::Watch, None) >= 0) { begin(p, {Act::Jail, Why::Sentence, findPlace(PlaceKind::Watch, None), None, Good::Bread, 0}, 600); return; }

  int bed, up; bedtime(p, bed, up);
  const bool night = inWindow(m, bed, up);
  int untilUp = minutesUntil(m, up);

  // --- alarm
  if (fires_ > 0 && a >= 14 && p.illness < 0.4f) {
    for (const Place& pl : places_) {
      if (pl.fire <= 0) continue;
      float near = 26.0f - static_cast<float>(reach(p.act.place, pl.id)) * 4;
      add(Act::FightFire, Why::Alarm, pl.id, 20, 80 + near + p.trait[Courage] * 26 + p.trait[Kindness] * 10 + (pl.id == home ? 60.0f : 0.0f) - static_cast<float>(pl.occupants.size()) * 0.9f);
    }
  }
  // --- body
  if (night) add(Act::Sleep, Why::Night, shelter, sooner(std::min(untilUp, 700), shelter), 86 + (60 - p.rest) * 0.5f);
  else if (p.rest < 18) add(Act::Sleep, Why::Exhausted, shelter, 120, 92 - p.rest);
  if (p.illness > 0.35f || p.injury > 0.5f) {
    Why w = p.illness > 0.35f ? Why::Ill : Why::Injured;
    add(Act::RestSick, w, shelter, 120, 84 + p.illness * 20);
    if (m > hm(9) && m < hm(17) && hh.coin > 25 && rng_.chance(0.4f)) add(Act::SeeHealer, w, findPlace(PlaceKind::Apothecary, p.act.place), 40, 104);
    if (m > hm(8) && m < hm(20)) if (const Id help = mender(p); help >= 0 && rng_.chance(0.5f)) add(Act::SeeHealer, w, houseOf(P(help)).home, 40, 106, help);
  }
  const bool meal = (minutesUntil(up, m + 1) < 110) ? p.food < 82 : inWindow(m, hm(11, 45), hm(13, 45)) ? p.food < 72 : inWindow(m, hm(17, 45), hm(20)) ? p.food < 80 : p.food < 32;
  if (meal && (!night || p.food < 12)) {
    bool supper = inWindow(m, hm(17, 45), hm(20));
    Id where = home;
    if (!supper && p.business >= 0 && p.act.kind == Act::Work && travelMinutes(p.act.place, shelter) > 2) where = p.act.place;
    if (where < 0) where = shelter;
    float s = 90 + (p.food < 32 ? 32 - p.food : 0);
    if (a >= 16 && hh.coin > (p.visitor ? 8.0f : 60.0f) && !(guest && L(p.lodging).kind == PlaceKind::House && supper) && (home < 0 || (supper && rng_.chance(0.10f + 0.08f * p.trait[Sociability])))) where = findPlace(PlaceKind::Tavern, p.act.place);
    add(Act::Eat, supper && where == home && hh.members.size() > 1 ? Why::FamilySupper : Why::Hungry, where, supper ? 45 : 25, s);
  }
  // --- young children
  if (a < 6) {
    if (!night) add(Act::Play, Why::Bored, shelter, 90, 60);
    if (!night && a >= 3 && !wet && dayTime) add(Act::Play, Why::Bored, findPlace(PlaceKind::Square, p.act.place), 60, 58);
    if (night || best.score < 0) add(Act::Sleep, Why::Night, shelter, 90, 60);
    begin(p, best.act, best.minutes); return;
  }
  // --- gatherings
  for (const Gathering& g : gatherings_) {
    if (now_ < g.start - 40 - extra(p.act.place, g.place) || now_ > g.end - 15 - extra(p.act.place, g.place) || p.illness > 0.35f || a < 6) continue;
    float s = 0; Why w = Why::Festival;
    if (g.kind == GatherKind::Festival) s = 74 + p.trait[Sociability] * 14;
    else if (g.kind == GatherKind::Meeting) { w = Why::Meeting; s = p.faction == g.power && !p.visitor ? (p.id == g.a ? 95.0f : 76.0f) : 0; }
    else if (g.kind == GatherKind::Trial) { w = Why::Trial; s = trialPull(p, g); }
    else {
      w = g.kind == GatherKind::Wedding ? Why::Wedding : g.kind == GatherKind::Funeral ? Why::Funeral : Why::Naming;
      bool self = p.id == g.a || p.id == g.b;
      float tie = 0;
      for (Id who : {g.a, g.b}) if (who >= 0 && who != p.id) { const Rel* r = findRel(p.id, who); if (r) tie = std::max(tie, r->affection + (related(p, P(who)) ? 40.0f : 0.0f)); }
      s = self ? 200 : tie > 22 ? 78 + tie * 0.3f : 0;
    }
    if (s > 0) add(Act::Attend, w, g.place, sooner(static_cast<int>(std::max<Minute>(15, g.end - now_ - 5)), g.place), s, g.a);
  }
  // --- business in someone else's town
  if (p.visitor && !night) {
    if (p.errand == Errand::Trade && m >= hm(6) && m < hm(18)) add(Act::Work, Why::Cart, findPlace(rng_.chance(0.6f) ? PlaceKind::Store : PlaceKind::Square, p.act.place), 70, 66);
    if (p.errand == Errand::Market && m >= hm(6) && m < hm(18)) add(Act::Chat, Why::Market, findPlace(rng_.chance(0.6f) ? PlaceKind::Square : PlaceKind::Store, p.act.place), 45, 66);
    if (p.errand == Errand::Kin && p.host >= 0 && present(P(p.host), p.lodging)) add(Act::Visit, Why::Kin, p.lodging, 75, 62, p.host);
  }
  // --- duty
  bool working = false;
  if (a >= 6 && a < 14 && date.weekday != kRestDay && m < hm(13, 45)) {
    Id sc = p.visitor ? None : findPlace(PlaceKind::School, p.act.place);
    if (sc >= 0 && m >= hm(8, 15) - extra(p.act.place, sc)) add(Act::School, Why::Lessons, sc, sooner(std::min(100, hm(14) - m), sc), 76 + p.trait[Diligence] * 8);
  }
  if (p.business >= 0) {
    const Business& b = B(p.business);
    bool nightJob = b.kind == BizKind::Tavern || b.kind == BizKind::Watch || b.kind == BizKind::Temple;
    bool off = date.weekday == kRestDay && !nightJob;
    if (!off && b.open && L(b.place).usable() && inWindow(m, p.shiftStart - 12 - extra(p.act.place, b.place), p.shiftEnd - 5)) {
      working = true;
      int left = minutesUntil(m, p.shiftEnd % kDay);
      Id where = b.workplace >= 0 && !(wet && weather_.rain > 0.75f) ? b.workplace : b.place;
      if (b.kind == BizKind::Watch && rng_.chance(0.55f)) {  // patrol
        const PlaceKind beat[] = {PlaceKind::Square, PlaceKind::Tavern, PlaceKind::Gate, PlaceKind::Riverbank, PlaceKind::Store};
        where = findPlace(beat[rng_.below(5)], None);
      }
      float s = 79 + p.trait[Diligence] * 7 + std::min(0.0f, p.mood + 40) * 0.25f;
      bool newborn = false;
      for (Id c : p.children) if (P(c).alive && day - P(c).birthDay < 40 && p.female) newborn = true;
      if (newborn) s -= 40;
      add(Act::Work, Why::Shift, where, sooner(std::min({left, where == b.place ? 110 : 90, m < hm(12) && m > hm(5) ? hm(12, 5) - m + 5 : 999}), where), s);
    }
  }
  // --- a place that is still being built needs every pair of hands
  if (raising_ >= 0 && a >= 15 && a < 68 && !p.visitor && !working && date.weekday != kRestDay && m >= hm(7) && m < hm(19) && weather_.rain < 0.7f && p.illness < 0.3f && p.injury < 0.3f)
    add(Act::Build, Why::Raising, raising_, 110, p.business < 0 ? 66 + p.trait[Diligence] * 8 : 48 + p.trait[Diligence] * 8);
  // --- household
  if (a >= 14 && !night && !p.visitor) {
    float days = rations(hh) / std::max(1.0f, static_cast<float>(hh.members.size()) * 0.9f);
    bool shopsOpen = m >= hm(8) && m < hm(18, 30);
    bool someoneShopping = false;
    for (Id q : hh.members) if (q != p.id && P(q).act.kind == Act::Shop) someoneShopping = true;
    if (shopsOpen && !someoneShopping && hh.coin > 4) {
      if (days < 2.6f) {
        // Whatever the larder has least of, if anyone is selling it.
        const Good foods[] = {Good::Bread, Good::Vegetables, Good::Fish, Good::Meat};
        Good g = Good::Bread; float low = 1e9f; Id at = None;
        for (Good f : foods) {
          Id s = findSeller(f, p.act.place); if (s < 0) continue;
          float q = hh.pantry[static_cast<int>(f)] + price(f) * (hh.coin < 80 ? 1.4f : 0.5f) + rng_.range(0, 3);
          if (q < low) { low = q; g = f; at = B(s).place; }
        }
        if (at >= 0) add(Act::Shop, Why::PantryLow, at, 15, 70 + (2.6f - days) * 14 + (working ? -8.0f : 6.0f), None, g);
      }
      struct Want { Good g; float need; }; const Want wants[] = {{Good::Wood, hh.pantry[static_cast<int>(Good::Wood)] < (date.season == Season::Winter ? 8.0f : 3.0f) ? 80.0f : 0.0f},
        {Good::Clothes, hh.clothesWear}, {Good::Tools, hh.toolWear}, {Good::Furniture, hh.furnitureWear}, {Good::Luxury, hh.coin > 700 ? hh.coin * 0.12f : 0.0f}};
      for (const Want& w : wants) {
        if (w.need < 70 || hh.coin < price(w.g) * 1.3f || p.lastShopDay == day) continue;
        Id s = findSeller(w.g, p.act.place); if (s < 0) continue;
        add(Act::Shop, date.weekday == kMarketDay ? Why::Market : Why::NeedGoods, B(s).place, 20, 58 + std::min(w.need, 120.0f) * 0.06f, None, w.g);
      }
    }
    bool toddler = false, minded = false;
    for (Id q : hh.members) { if (ageOn(P(q), day) < 6 && present(P(q), home)) toddler = true; else if (q != p.id && ageOn(P(q), day) >= 14 && present(P(q), home)) minded = true; }
    if (toddler && !minded && home >= 0) add(Act::Childcare, Why::Baby, home, 60, 68 + p.trait[Kindness] * 6);
    int recent = 0; for (size_t i = p.diary.size() > 6 ? p.diary.size() - 6 : 0; i < p.diary.size(); ++i) if (p.diary[i].act.kind == Act::Chores) ++recent;
    if (home >= 0 && !working) add(Act::Chores, Why::HouseWork, home, 60, 44 + p.trait[Diligence] * 10 - static_cast<float>(recent) * 9 - (p.act.kind == Act::Chores ? 14.0f : 0.0f));
    if (p.business < 0 && a < 64 && m > hm(9) && m < hm(15) && date.weekday != kRestDay && hh.coin < 500 && !businesses_.empty() && p.act.kind != Act::SeekWork && rng_.chance(0.25f)) {
      const Business& b = B(static_cast<Id>(rng_.below(static_cast<int>(businesses_.size()))));
      add(Act::SeekWork, Why::Jobless, b.place, 30, 62, b.owner);
    }
  }
  // --- company, faith, love and pleasure
  if (!night) {
    const Id square = findPlace(PlaceKind::Square, p.act.place), tavern = a >= 16 ? findPlace(PlaceKind::Tavern, p.act.place) : None;
    float lonely = (100 - p.social) * 0.42f + p.trait[Sociability] * 14, bored = (100 - p.joy) * 0.42f;
    if (tavern >= 0 && evening && hh.coin > 12 && L(tavern).usable())
      add(Act::Drink, p.mood < -25 ? Why::Troubled : lonely > bored ? Why::Lonely : Why::Bored, tavern, rng_.between(50, 110), 26 + lonely + bored * 0.4f + (p.mood < -25 ? 8.0f : 0.0f) - (p.lastTavernDay == day ? 25.0f : 0.0f) - (hh.coin < 40 ? 15.0f : 0.0f));
    if (dayTime && !wet) add(Act::Chat, date.weekday == kMarketDay ? Why::Market : Why::Lonely, square, 40, 24 + lonely + (date.weekday == kMarketDay ? 10.0f : 0.0f) + (p.act.kind == Act::Chat ? -14.0f : 0.0f));
    if (m > hm(9) && m < hm(21) && !p.rels.empty()) {
      Id friendId = None; float fs = 32;
      for (int k = 0; k < 8; ++k) {
        const Rel& r = p.rels[static_cast<size_t>(rng_.below(static_cast<int>(p.rels.size())))];
        const Person& q = P(r.other);
        if (!q.alive || !q.inTown || q.player || q.household == p.household || q.household < 0) continue;
        float v = r.affection + rng_.range(0, 25) - (r.lastMetDay == day ? 25.0f : 0.0f);
        if (v > fs && houseOf(q).home >= 0 && awakeHere(q, houseOf(q).home)) { fs = v; friendId = q.id; }
      }
      if (friendId >= 0) add(Act::Visit, Why::Friend, houseOf(P(friendId)).home, rng_.between(40, 90), 24 + lonely + fs * 0.16f, friendId);
    }
    Id temple = findPlace(PlaceKind::Temple, p.act.place);
    float griefPull = 0; Id mourned = None;
    for (const Memory& e : p.memories) if (e.feeling < -0.5f && e.strength > 0.35f) { const Event* ev = findEvent(e.event); if (ev && ev->kind == Ev::Death) { float g = -e.feeling * e.strength; if (g > griefPull) { griefPull = g; mourned = ev->a; } } }
    if (griefPull > 0 && dayTime && rng_.chance(0.3f)) add(Act::Mourn, Why::Grief, findPlace(PlaceKind::Graveyard, None), 35, 44 + griefPull * 34, mourned);
    if (temple >= 0 && p.lastWorshipDay != day && m > hm(7) && m < hm(20))
      add(Act::Worship, griefPull > 0.4f ? Why::Grief : Why::Faith, temple, 45, (100 - p.faith) * 0.6f + (date.weekday == kRestDay && m < hm(11, 30) ? 44.0f : 8.0f));
    if (p.partner >= 0 && p.bond != Bond::Married && a >= 18 && m > hm(10) && m < hm(21, 30)) {
      Person& q = P(p.partner);
      bool free = q.alive && q.inTown && !q.player && q.act.kind != Act::Sleep && q.act.kind != Act::Work && q.act.kind != Act::Jail && q.act.kind != Act::Court && q.arriveT <= now_ && q.illness < 0.3f;
      if (free && rng_.chance(0.5f)) add(Act::Court, Why::Romance, wet ? tavern : findPlace(rng_.chance(0.5f) ? PlaceKind::Riverbank : PlaceKind::Square, p.act.place), 75, 74, q.id);
    }
    float hob = 26 + bored + p.trait[Openness] * 8 + (p.act.kind == Act::Hobby ? -10.0f : 0.0f);
    bool outdoorsy = p.hobby == Hobby::Fishing || p.hobby == Hobby::Foraging || p.hobby == Hobby::Sketching;
    if (!(outdoorsy && (wet || !dayTime))) {
      Id where = p.hobby == Hobby::Fishing || p.hobby == Hobby::Sketching ? findPlace(PlaceKind::Riverbank, p.act.place) : p.hobby == Hobby::Foraging ? findPlace(PlaceKind::Woods, None) : p.hobby == Hobby::Dice && evening ? tavern : shelter;
      add(Act::Hobby, Why::Bored, where, 70, hob);
    }
    if (!wet && m > hm(6) && m < hm(21)) add(Act::Stroll, p.mood < -15 ? Why::Troubled : Why::Restless, findPlace(rng_.chance(0.6f) ? PlaceKind::Riverbank : PlaceKind::Square, None), 35, 24 + bored * 0.7f + p.trait[Openness] * 6);
    if (a < 14) add(Act::Play, Why::Bored, wet ? shelter : square, 70, 34 + bored + 10);
  }
  // --- temptation
  if (a >= 15 && p.trait[Honesty] < -0.15f && (night || evening) && p.injury < 0.3f && p.wantedFor < 0) {
    float poor = hh.coin < 25 ? 1.0f : hh.coin < 80 ? 0.4f : 0.05f;
    if (rng_.chance((0.0001f + 0.0022f * poor) * (-p.trait[Honesty]) * (1.0f + p.trait[Courage] * 0.5f))) {
      Id target = None; float loot = 0;
      for (int k = 0; k < 6 && !businesses_.empty(); ++k) {
        const Business& b = B(static_cast<Id>(rng_.below(static_cast<int>(businesses_.size()))));
        if (b.civic || b.id == p.business || !b.open) continue;
        float v = b.coin - static_cast<float>(L(b.place).occupants.size()) * 60;
        if (v > loot) { loot = v; target = b.place; }
      }
      if (target >= 0) add(Act::Steal, poor > 0.3f ? Why::Desperate : Why::Greedy, target, 15, 130);
    }
  }
  if (best.score < -1e8f) { begin(p, {Act::Idle, Why::Restless, shelter, None, Good::Bread, 0}, 30); return; }
  if (best.act.kind == Act::Court) {  // takes two
    Person& q = P(best.act.who);
    settle(q); finishActivity(q, static_cast<int>(now_ - std::min(now_, q.arriveT)));
    if (q.alive && q.inTown) { Activity mine = best.act; mine.who = p.id; begin(q, mine, best.minutes + 3); }
  }
  begin(p, best.act, best.minutes);
}

// What an activity achieved, once it ends or is cut short.
void Town::finishActivity(Person& p, int minutes) {
  if (minutes <= 0) return;
  const float h = static_cast<float>(minutes) / 60.0f;
  const int day = today();
  Household& hh = houseOf(p);
  const Id place = p.act.place;
  switch (p.act.kind) {
    case Act::Eat: {
      if (minutes < 10) break;
      float need = ageOn(p, day) < 12 ? 0.22f : 0.34f;
      const Place& pl = L(place);
      float got = 0;
      if (pl.kind == PlaceKind::Tavern && hh.coin >= 7) {
        Business& t = B(pl.business); float cost = 6.5f; hh.coin -= cost; t.coin += cost * (1 - taxRate_); treasury_ += cost * taxRate_; t.soldToday += cost; got = need; p.joy += 6;
      } else got = consumeFood(p.visitor && pl.household >= 0 ? households_[static_cast<size_t>(pl.household)] : hh, need);  // a guest eats at the host's table
      if (got < need * 0.5f && treasury_ > 20 && pot_) {  // temple alms for those with nothing
        treasury_ -= 2; got = need * 0.8f;
      }
      p.food = clampf(p.food + 62 * got / need, 0, 100);
      mingle(p, minutes); break;
    }
    case Act::Work: workHours(p, h); if (P(p.id).business >= 0 && B(p.business).kind == BizKind::Watch) watchDuty(p); mingle(p, minutes / 2); break;
    case Act::School: for (int k = 0; k < kBizKinds; ++k) if (p.skill[k] < 15) p.skill[k] += 0.01f * h * (1.2f + p.trait[Diligence]); mingle(p, minutes / 2); break;
    case Act::Shop: {
      if (minutes < 5) break;
      p.lastShopDay = day;
      Good g = p.act.good; float ration = goodInfo(g).ration;
      if (ration > 0) {
        float want = static_cast<float>(hh.members.size()) * 1.6f / ration, afford = hh.coin * 0.6f / std::max(0.5f, price(g));
        buyFor(hh, g, std::min(want, afford));
      } else if (g == Good::Wood) buyFor(hh, g, std::min(18.0f, hh.coin * 0.4f / price(g)));
      else if (buyFor(hh, g, 1)) {
        if (g == Good::Clothes) hh.clothesWear -= 80;
        if (g == Good::Tools) hh.toolWear -= 80;
        if (g == Good::Furniture) hh.furnitureWear -= 90;
        p.joy = clampf(p.joy + 8, 0, 100);
      }
      mingle(p, 25); break;
    }
    case Act::Drink: {
      p.lastTavernDay = day;
      float cups = std::min(h * 1.3f + 0.5f, 3.0f), cost = cups * price(Good::Ale); Id t = L(place).business;
      if (t >= 0 && hh.coin > cost) { hh.coin -= cost; B(t).coin += cost * (1 - taxRate_); treasury_ += cost * taxRate_; B(t).soldToday += cost; B(t).stock[static_cast<int>(Good::Ale)] = std::max(0.0f, B(t).stock[static_cast<int>(Good::Ale)] - cups); }
      p.joy = clampf(p.joy + 16 * h, 0, 100); mingle(p, minutes * 2); break;
    }
    case Act::Visit: p.joy = clampf(p.joy + 9 * h, 0, 100); if (p.act.who >= 0 && awakeHere(P(p.act.who), place)) { converse(p, P(p.act.who)); } mingle(p, minutes); break;
    case Act::Chat: p.joy = clampf(p.joy + 7 * h, 0, 100); mingle(p, minutes * 3 / 2); break;
    case Act::Stroll: p.joy = clampf(p.joy + 18 * h, 0, 100); mingle(p, minutes / 2); break;
    case Act::Play: p.joy = clampf(p.joy + 22 * h, 0, 100); p.social = clampf(p.social + 10 * h, 0, 100); mingle(p, minutes / 2); break;
    case Act::Hobby: p.joy = clampf(p.joy + 24 * h, 0, 100); if (p.hobby == Hobby::Fishing) hh.pantry[static_cast<int>(Good::Fish)] += 0.5f * h; if (p.hobby == Hobby::Gardening && dateOf(now_).season != Season::Winter) hh.pantry[static_cast<int>(Good::Vegetables)] += 0.5f * h; break;
    case Act::Chores: hh.clothesWear -= 0.8f * h; hh.furnitureWear -= 0.8f * h; mingle(p, minutes / 3); break;
    case Act::Childcare: p.joy = clampf(p.joy + 4 * h, 0, 100); mingle(p, minutes / 2); break;
    case Act::Worship: p.faith = clampf(p.faith + 75 * h, 0, 100); p.lastWorshipDay = day; prayed(p, h); mingle(p, minutes / 2); break;
    case Act::Mourn: p.faith = clampf(p.faith + 20 * h, 0, 100); for (Memory& e : p.memories) if (e.feeling < -0.3f) e.strength *= 0.96f; break;
    case Act::Attend: p.joy = clampf(p.joy + (p.act.why == Why::Funeral || p.act.why == Why::Trial ? 2.0f : 26.0f) * h, 0, 100); mingle(p, minutes * 3 / 2); break;
    case Act::Court:
      p.joy = clampf(p.joy + 25 * h, 0, 100);
      if (p.act.who >= 0 && present(P(p.act.who), place)) {
        Rel& r = rel(p.id, p.act.who); float c = compat(p, P(p.act.who));
        r.affection = clampf(r.affection + (3.0f + 5 * c) * h, -100, 100); r.trust = clampf(r.trust + 2.4f * h, -100, 100); r.attraction = clampf(r.attraction + (3 + 3 * c) * h, 0, 100); r.lastMetDay = day; p.social = clampf(p.social + 25 * h, 0, 100);
      }
      break;
    case Act::SeeHealer: {
      Id s = L(place).business; float cost = price(Good::Medicine);
      if (s >= 0 && minutes > 20 && hh.coin >= cost) {
        Business& b = B(s); float& med = b.stock[static_cast<int>(Good::Medicine)];
        float strength = med >= 1 ? 0.4f : 0.18f; med = std::max(0.0f, med - 1); hh.coin -= cost; b.coin += cost; b.soldToday += cost;
        p.illness = std::max(0.0f, p.illness - strength); p.injury = std::max(0.0f, p.injury - strength);
      } else if (s < 0 && minutes > 20 && p.act.who >= 0 && awakeHere(P(p.act.who), place)) {  // somebody who can do more than an apothecary
        Person& who = P(p.act.who); p.illness = std::max(0.0f, p.illness - 0.45f); p.injury = std::max(0.0f, p.injury - 0.45f); who.health = std::max(20.0f, who.health - 2); if (hh.coin > 12 && who.household != p.household) { hh.coin -= 4; houseOf(who).coin += 4; }
        const int32_t e = happen(Ev::Wonder, who.id, p.id, place, 0, 2); events_.back().closed = true; learn(p, e, who.id, None, 0, 1); witness(e, place);
      }
      break;
    }
    case Act::SeekWork: {
      Id bid = L(place).business;
      if (bid >= 0 && minutes > 10) { Business& b = B(bid); if (b.open && static_cast<int>(b.staff.size()) < b.slots && (b.civic || b.coin > b.wage * 60) && (p.skill[static_cast<int>(b.kind)] > 12 || rng_.chance(0.3f))) hire(p.id, bid); }
      break;
    }
    case Act::Build: laid_ += h * (0.6f + 0.006f * p.skill[static_cast<int>(BizKind::Builder)]) * (ageOn(p, day) < 18 ? 0.6f : 1.0f); p.skill[static_cast<int>(BizKind::Builder)] = std::min(100.0f, p.skill[static_cast<int>(BizKind::Builder)] + 0.03f * h); p.joblessDays = 0; p.joy = clampf(p.joy + 4 * h, 0, 100); mingle(p, minutes); break;
    case Act::Steal: if (minutes >= 10) commitTheft(p, place); break;
    case Act::Jail: p.food = std::max(p.food, 60.0f); if (p.jailUntilDay <= day) happen(Ev::Freed, p.id, None, place, 0, 0); break;
    default: break;
  }
}

}  // namespace hz
