// People on the road. Whoever sets out is really gone from home, really arrives,
// meets people there, and carries what they know in both directions.
#include "horizon/region.h"
#include <algorithm>

namespace hz {

Id Town::localOf(int32_t soul) const {
  if (soul == kPlayerSoul) return player_;
  if (soul < 0) return None;
  if (soul >> 20 == index_) return soul & 0xfffff;
  auto it = souls_.find(soul); return it == souls_.end() ? None : it->second;
}

int Region::homeOf(int32_t soul) const {
  auto it = std::lower_bound(moved_.begin(), moved_.end(), soul, [](const Moved& m, int32_t s) { return m.soul < s; });
  return it != moved_.end() && it->soul == soul ? it->town : soul >> 20;
}

// The far town's own record of someone. Parents are recorded too, so that brothers and
// sisters who meet there still know that is what they are.
Id Region::mirror(int src, Id who, int dst, int depth) {
  if (who < 0) return None;
  const Person& s = at(src).P(who); Town& d = at(dst);
  if (s.player) return meetPlayer(dst);
  Id id = d.localOf(s.soul); if (id >= 0) return id;
  d.people_.emplace_back(); Person& p = d.people_.back(); id = static_cast<Id>(d.people_.size()) - 1;
  p.id = id; p.soul = s.soul; p.given = s.given; p.family = s.family; p.born = s.born; p.house = s.house; p.forebear = s.forebear; p.faction = s.faction; p.rank = s.rank; p.female = s.female; p.alive = s.alive; p.inTown = false;
  p.birthDay = s.birthDay; p.deathDay = s.deathDay; p.livesIn = static_cast<int16_t>(homeOf(s.soul)); p.likesWomen = s.likesWomen; p.likesMen = s.likesMen; p.folk = s.folk; p.hair = s.hair; p.build = s.build; p.hobby = s.hobby; p.dream = s.dream;
  for (int i = 0; i < TraitCount; ++i) p.trait[i] = s.trait[i];
  for (int i = 0; i < kBizKinds; ++i) p.skill[i] = s.skill[i];
  d.souls_[p.soul] = id;
  if (depth > 0) { const Id m = mirror(src, s.mother, dst, depth - 1), f = mirror(src, s.father, dst, depth - 1); Person& q = d.P(id); q.mother = m; q.father = f; }
  return id;
}

Id Region::meetPlayer(int t) {
  Town& w = at(t); if (w.player_ >= 0) return w.player_;
  Person& p = w.newPerson(false, w.today() - 25 * kDaysPerYear, ""); p.player = true; p.soul = kPlayerSoul; p.inTown = false; p.livesIn = -1; p.given = "Traveller";
  for (float& v : p.trait) v = 0;
  if (player_ >= 0) { const Town& h = town(player_); const Person& me = h.P(h.player_); p.given = me.given; p.family = p.born = me.family; p.house = me.house; p.female = me.female; p.folk = me.folk; p.birthDay = me.birthDay; p.faction = me.faction; p.rank = me.rank; for (int i = 0; i < TraitCount; ++i) p.trait[i] = me.trait[i]; }
  w.player_ = p.id; w.joinHousehold(p.id, w.newHousehold(None, 0)); p.endT = INT64_MAX; p.act.place = w.findPlace(PlaceKind::Gate, None);
  return w.player_;
}

void Region::addPlayer(int t, const std::string& given, const std::string& family) {
  if (player_ >= 0 || t < 0 || t >= size()) return;
  player_ = t; at(t).addPlayer(given, family);
}

void Region::setPlayerFolk(Folk f) { for (auto& t : towns_) t->setPlayerFolk(f); }
void Region::renamePlayer(const std::string& given, const std::string& family) { for (auto& t : towns_) t->renamePlayer(given, family); }

DeedResult Region::travel(int to) {
  sync();
  if (depths_->inside >= 0) return {false, "You are inside " + history_->marks[static_cast<size_t>(depths_->inside)].name + ". Leave first."};
  if (outside_) return {false, "You are already out in the country."};
  if (wilds_->facing >= 0) return {false, facingText()};
  if (player_ >= 0 && to >= 0 && to < size() && to != player_ && minutesBetween(player_, to) >= 0 && waylaid(to)) return {false, facingText()};
  return walkTo(to);
}

void Region::leaveTown() {
  Town& a = at(player_); Person& me = a.P(a.player_);
  std::vector<Id>& o = a.L(me.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me.id), o.end()); me.inTown = false; me.away = true; me.act.place = a.findPlace(PlaceKind::Gate, None);
}

// At the gate, with everything they were carrying.
void Region::enterTown(int to) {
  const bool firstTime = at(to).player_ < 0 || (to != player_ && at(to).P(at(to).player_).rels.empty());
  const Id id = meetPlayer(to); Town &a = at(player_), &b = at(to); Person& you = b.P(id);
  if (to != player_) {
    Household &ha = a.houseOf(a.P(a.player_)), &hb = b.houseOf(you);
    const bool family = ha.members.size() > 1; const float purse = family ? std::min(ha.coin, std::max(40.0f, ha.coin * 0.4f)) : ha.coin;  // the rest stays with whoever is at home
    ha.coin -= purse; hb.coin += purse; if (!family && ha.home < 0) for (int g = 0; g < kGoods; ++g) { hb.pantry[g] += ha.pantry[g]; ha.pantry[g] = 0; }
    const Person& was = a.P(a.player_); you.birthDay = was.birthDay; you.folk = was.folk; you.female = was.female; you.injury = std::max(you.injury, was.injury); for (int i = 0; i < kBizKinds; ++i) you.skill[i] = was.skill[i];
  }
  you.inTown = true; you.away = false; you.act = {}; you.act.place = b.findPlace(PlaceKind::Gate, None); b.L(you.act.place).occupants.push_back(id); you.from = None; you.departT = you.arriveT = b.now_; you.endT = INT64_MAX; you.settledT = b.now_;
  player_ = to; b.placed_ = a.placed_;
  if (firstTime) b.happen(Ev::Arrived, id, None, you.act.place, 0, 1);
}

DeedResult Region::placePlayer(int to) {
  if (player_ < 0 || to < 0 || to >= size()) return {false, "There is nowhere to go."};
  if (depths_->inside >= 0) return {false, "You are inside " + history_->marks[static_cast<size_t>(depths_->inside)].name + ". Leave first."};
  sync(); at(player_).placed_ = true; if (!outside_ && to == player_) return {true, ""};
  if (!outside_) leaveTown();
  outside_ = false; wilds_->facing = -1; wilds_->bound = -1; enterTown(to);
  std::string text = homeFromTheWild(); watchPlayer(); return {true, text};
}

bool Region::placeOutside(Vec2 cell) {
  const float n = static_cast<float>(map_.n); if (player_ < 0 || depths_->inside >= 0 || !(cell.x >= 0 && cell.x <= n && cell.y >= 0 && cell.y <= n)) return false;
  if (!outside_) { sync(); at(player_).placed_ = true; leaveTown(); outside_ = true; wilds_->facing = -1; wilds_->bound = -1; musterCompany(); }
  cell_ = cell; for (Landmark& m : sights_->list) if (std::fabs(static_cast<float>(m.x) + 0.5f - cell.x) < 0.6f && std::fabs(static_cast<float>(m.y) + 0.5f - cell.y) < 0.6f) m.seen = 1;
  return true;
}

Vec2 Region::playerCell() const { if (outside_ || player_ < 0) return cell_; const Site& s = sites_[static_cast<size_t>(player_)]; return {static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f}; }

DeedResult Region::walkTo(int to) {
  if (player_ < 0 || to < 0 || to >= size() || to == player_) return {false, "You are already here."};
  const int mins = travelMinutes(to); if (mins < 0) return {false, "There is no open road to " + sites_[static_cast<size_t>(to)].name + "."};
  const Animal* up = mount(); const std::string how = up ? "You rode " + up->name + " for " : "You walked "; leaveTown(); advance(mins); enterTown(to); const Town& b = at(to);
  return {true, how + std::to_string(mins / 60) + (mins / 60 == 1 ? " hour" : " hours") + (mins % 60 >= 10 ? " and " + std::to_string(mins % 60 / 10 * 10) + " minutes" : "") + " to " + b.name_ + "."};
}

// ---------------------------------------------------------------- setting out and coming back

bool Region::canGo(int t, const Person& p) const {
  const Town& w = town(t); const int a = w.age(p);
  return w.resident(p) && p.jailUntilDay <= w.today() && p.illness < 0.2f && p.injury < 0.3f && p.pregnantUntil == 0 && a <= 72 && (p.bond == Bond::None || p.bond == Bond::Married) && p.act.kind != Act::FightFire && p.act.kind != Act::Jail;
}

bool Region::setPath(Journey& j, int from, int to) {
  j.via = route(from, to); const int mins = minutesBetween(from, to); if (j.via.empty() || mins < 0) return false;
  j.departT = now_; j.arriveT = now_ + (j.errand == Errand::Trade || j.errand == Errand::Moving ? mins * 5 / 4 : mins); return true;
}

bool Region::send(Errand why, int from, int to, const std::vector<Id>& party, int32_t host, std::vector<Lot> cargo) {
  Journey j; j.errand = why; j.from = static_cast<int16_t>(from); j.to = static_cast<int16_t>(to); j.party = party; j.host = host;
  if (party.empty() || !setPath(j, from, to)) return false;
  take(cargo); j.cargo = std::move(cargo); j.id = nextJourney_++;
  Town& w = at(from);
  for (Id i : party) {
    Person& p = w.P(i); std::vector<Id>& o = w.L(p.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), i), o.end());
    w.settle(p); p.inTown = false; p.away = true; p.act = {}; p.act.kind = Act::Away; p.act.place = w.findPlace(PlaceKind::Gate, None); p.from = None;
  }
  journeys_.push_back(std::move(j)); return true;
}

void Region::arrive(Journey& j) {
  if (j.errand == Errand::Moving) { migrate(j.from, at(j.from).P(j.party[0]).household, j.to); j.stage = Stage::Done; return; }
  Town &home = at(j.from), &w = at(j.to); const Id gate = w.findPlace(PlaceKind::Gate, None);
  const Id host = j.errand == Errand::Kin ? w.localOf(j.host) : None;
  Id room = host >= 0 && w.P(host).household >= 0 ? w.houseOf(w.P(host)).home : None;
  if (room < 0) room = w.findPlace(PlaceKind::Tavern, gate);
  j.there.clear();
  for (Id i : j.party) {
    const Id id = mirror(j.from, i, j.to, 2); const Person& s = home.P(i); Person& v = w.P(id); j.there.push_back(id);
    v.family = s.family; v.house = s.house; v.faction = s.faction; v.rank = s.rank; v.birthDay = s.birthDay; v.folk = s.folk; v.inTown = v.visitor = true; v.away = false; v.errand = j.errand; v.host = host; v.lodging = room; v.livesIn = j.from; v.partner = None; v.bond = Bond::None;
    v.food = std::max(45.0f, s.food); v.rest = 65; v.social = s.social; v.joy = s.joy; v.faith = s.faith; v.mood = s.mood; v.health = s.health; v.illness = 0; v.injury = s.injury; v.jailUntilDay = 0;
    for (int k = 0; k < kBizKinds; ++k) v.skill[k] = s.skill[k];
    Household& hh = home.houseOf(s); const float purse = home.age(s) < 14 ? 0 : std::min(j.errand == Errand::Trade ? 20.0f : 60.0f, hh.coin * 0.3f); hh.coin -= purse;
    if (v.household < 0) { const Id g = w.newHousehold(None, 0); w.households_.back().guest = true; for (float& q : w.households_.back().pantry) q = 0; v.household = g; }
    Household& mine = w.houseOf(v); mine.members.assign(1, id); mine.coin = purse;
    v.act = {}; v.act.place = gate; w.L(gate).occupants.push_back(id); v.from = None; v.departT = v.arriveT = v.settledT = w.now_; w.scheduleWake(v, w.now_ + 1);
    std::vector<Tale> tales; Tale t; for (const Memory& m : s.memories) if (tell(j.from, m, t, false)) tales.push_back(t);
    for (const Tale& q : tales) remember(j.to, id, q);
  }
  for (Id a : j.there) {
    for (Id b : j.there) if (a != b) { Rel& r = w.rel(a, b); r.affection = std::max(r.affection, 45.0f); r.trust = std::max(r.trust, 40.0f); r.familiarity = 80; }
    if (host >= 0) for (int k = 0; k < 2; ++k) { Rel& r = k ? w.rel(host, a) : w.rel(a, host); if (r.familiarity < 30) { r.affection = std::max(r.affection, 42.0f); r.trust = std::max(r.trust, 35.0f); r.familiarity = 60; } }
  }
  if (home.feverUntil_ > home.today() && w.feverUntil_ < w.today() - 200 && rng_.chance(0.10f)) w.startFever();  // sickness travels too
  if (j.robbed >= 0) { robbedOnRoad(j.robbed, j.to, j.there[0]); j.robbed = -1; }
  if (j.met >= 0) toldOfBeasts(j, j.to, j.there);
  if (!j.cargo.empty()) sell(j.to, j.from, j.cargo);
  j.stage = Stage::There;
  const Minute day = now_ - now_ % kDay;
  if (j.errand == Errand::Trade) j.leaveT = day + kDay + hm(7);  // a night at the inn, and the inn is where news is traded
  else if (j.errand == Errand::Market) j.leaveT = std::max(now_ + 180, day + hm(14));
  else j.leaveT = day + kDay * rng_.between(2, 4) + hm(9);
}

void Region::turnBack(Journey& j) {
  Town& w = at(j.to);
  for (Id i : j.there) if (w.P(i).jailUntilDay > w.today()) { j.leaveT += kDay; return; }  // nobody leaves a friend in a cell
  if (!setPath(j, j.to, j.from)) { j.leaveT += kDay; return; }  // the road is shut; wait
  if (j.errand == Errand::Trade) {
    std::vector<Lot> back; loadCart(j.to, j.from, sites_[static_cast<size_t>(j.from)].kind == SiteKind::City ? 800.0f : 500.0f, back); take(back);
    j.cargo.insert(j.cargo.end(), back.begin(), back.end());
  }
  for (size_t k = 0; k < j.there.size(); ++k) {
    Person& v = w.P(j.there[k]);
    if (j.errand == Errand::Market && w.age(v) >= 16) {  // buy what cannot be had at home
      Household& hh = at(j.from).houseOf(at(j.from).P(j.party[k]));
      for (Good g : {Good::Clothes, Good::Tools}) {
        float& wear = g == Good::Clothes ? hh.clothesWear : hh.toolWear; const float cost = w.price(g); const Id s = w.findSeller(g, None);
        if (wear < 60 || s < 0 || hh.coin < cost * 1.5f || at(j.from).findSeller(g, None) >= 0) continue;
        hh.coin -= cost; Business& b = w.B(s); b.coin += cost * (1 - w.taxRate_); w.treasury_ += cost * w.taxRate_; b.soldToday += cost; b.stock[static_cast<int>(g)] -= 1; w.sold_[static_cast<int>(g)] += 1; wear -= 80;
      }
    }
    std::vector<Id>& o = w.L(v.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), v.id), o.end());
    v.inTown = v.visitor = false; v.act = {}; v.act.kind = Act::Away; v.act.place = w.findPlace(PlaceKind::Gate, None); w.houseOf(v).members.clear();
  }
  j.stage = Stage::Back;
}

void Region::comeHome(Journey& j) {
  Town &w = at(j.from), &far = at(j.to); const Id gate = w.findPlace(PlaceKind::Gate, None);
  for (size_t k = 0; k < j.party.size(); ++k) {
    Person& p = w.P(j.party[k]); Person& v = far.P(j.there[k]);
    if (!p.alive) continue;
    Household& purse = far.houseOf(v); if (p.household >= 0) w.houseOf(p).coin += purse.coin;
    purse.coin = 0;
    p.inTown = true; p.away = false; p.act = {}; p.act.place = gate; w.L(gate).occupants.push_back(p.id); p.from = None; p.departT = p.arriveT = p.settledT = w.now_; p.food = std::max(50.0f, v.food); p.rest = std::max(40.0f, v.rest); p.social = v.social; p.joy = clampf(v.joy + 15, 0, 100); p.faith = v.faith; p.injury = v.injury; w.scheduleWake(p, w.now_ + 2);
    std::vector<Tale> tales; Tale t; for (const Memory& m : v.memories) if (tell(j.to, m, t, false)) tales.push_back(t);
    v.memories.clear(); for (const Tale& q : tales) remember(j.from, p.id, q);
    // What happened at home in the meantime reaches them at the door.
    for (size_t e = w.events_.size(); e-- > 0 && w.events_[e].t > j.departT - 3 * kDay;) {
      const Event ev = w.events_[e]; if ((ev.kind != Ev::Death && ev.kind != Ev::Birth && ev.kind != Ev::Wedding && ev.kind != Ev::Fire) || ev.origin >= 0) continue;
      bool close = ev.kind == Ev::Fire; for (Id x : {ev.a, ev.b}) if (x >= 0 && x != p.id) { const Rel* r = w.findRel(p.id, x); close = close || (r && r->affection > 45) || w.related(p, w.P(x)); }
      if (close) w.learn(p, ev.id, None, None, 0, 0.9f);
    }
  }
  if (j.met >= 0) toldOfBeasts(j, j.from, j.party);
  if (j.robbed >= 0 && at(j.from).P(j.party[0]).alive) robbedOnRoad(j.robbed, j.from, j.party[0]);
  if (!j.cargo.empty()) sell(j.from, j.from, j.cargo);
  j.stage = Stage::Done;
}

// ---------------------------------------------------------------- news

bool Region::tell(int src, const Memory& m, Tale& out, bool everything) const {
  const Town& w = town(src); const Event* e = w.findEvent(m.event); if (!e) return false;
  const bool mine = w.player_ >= 0 && (m.blamed == w.player_ || e->a == w.player_ || e->b == w.player_);
  const Town::Impact im = w.impactOf(e->kind);
  if (!everything && !mine && (e->kind == Ev::Festival || e->kind == Ev::HarvestGood || im.gravity < 0.34f || m.strength < 0.12f || e->weight < (e->origin < 0 ? 1 : 0))) return false;
  auto soul = [&](Id i) { return i >= 0 ? w.P(i).soul : -1; };
  out = Tale{}; out.town = e->origin >= 0 ? e->origin : static_cast<int16_t>(src); out.id = e->origin >= 0 ? e->originId : e->id;
  out.kind = e->kind; out.power = e->power; out.t = e->t; out.amount = e->amount; out.blamed = soul(m.blamed); out.day = m.day; out.strength = m.strength; out.feeling = m.feeling; out.retellings = m.retellings; out.firsthand = m.firsthand;
  out.soulA = im.moral < -0.1f || e->kind == Ev::Rumour ? out.blamed : soul(e->a); out.soulB = soul(e->b);  // the teller only knows who they think it was
  if (e->origin >= 0 || !e->tale.empty()) out.text = e->tale;
  else { const bool known = m.blamed < 0 && e->kind >= Ev::Mauled && e->kind < Ev::Count;  // nobody hides having faced a beast
    out.text = w.describe(*e, known ? e->a : m.blamed, everything ? None : kOutsider); if (out.text.find(w.name_) == std::string::npos) out.text += ", over in " + w.name_; }
  return true;
}

// The far town's note of something that happened elsewhere, or the original if it happened right there.
int32_t Region::record(int dst, const Tale& t) {
  Town& w = at(dst);
  if (t.town == dst) return w.findEvent(t.id) ? t.id : -1;
  for (int32_t id : w.foreign_) { const Event* e = w.findEvent(id); if (e && e->originId == t.id && e->origin == t.town && e->tale == t.text) return id; }
  if (t.soulA == kPlayerSoul || t.soulB == kPlayerSoul || t.blamed == kPlayerSoul) meetPlayer(dst);
  Event e; e.id = w.nextEvent_++; e.kind = t.kind; e.t = t.t; e.a = w.localOf(t.soulA); e.b = w.localOf(t.soulB); e.amount = t.amount; e.closed = true; e.weight = 0; e.origin = t.town; e.originId = t.id; e.tale = t.text; e.power = t.power;
  if (w.eventAt_.empty()) w.eventBase_ = e.id;
  w.eventAt_.push_back(static_cast<int32_t>(w.events_.size())); w.events_.push_back(e); w.foreign_.push_back(e.id);
  if (t.kind == Ev::Death && e.a >= 0) { Person& gone = w.P(e.a); if (!gone.inTown && !gone.away && gone.livesIn != dst) { gone.alive = false; gone.deathDay = static_cast<int32_t>(t.t / kDay); } }  // now this town knows it too
  return e.id;
}

void Region::remember(int dst, Id who, const Tale& t) {
  const int32_t id = record(dst, t); if (id < 0) return;
  Town& w = at(dst); Person& p = w.P(who);
  for (const Memory& m : p.memories) if (m.event == id) return;
  if (p.memories.size() >= 36) return;
  Memory m; m.event = id; m.blamed = w.localOf(t.blamed); m.day = t.day; m.strength = t.strength; m.feeling = t.feeling; m.retellings = t.retellings; m.firsthand = t.firsthand;
  p.memories.push_back(m);
}

// ---------------------------------------------------------------- families spread across the country

void Region::bindFamilies() {
  // Before the story starts, some people had already left one place for another.
  for (int b = 0; b < size(); ++b) {
    const int want = std::max(4, static_cast<int>(town(b).people().size()) / 26);
    for (int n = 0, tries = 0; n < want && tries < 400; ++tries) {
      const int a = rng_.below(size()); if (a == b) continue;
      const int mins = minutesBetween(a, b); if (mins < 0 || !rng_.chance(90.0f / static_cast<float>(60 + mins))) continue;
      Town &ta = at(a), &tb = at(b); const Id x = rng_.below(static_cast<int>(ta.people_.size())), y = rng_.below(static_cast<int>(tb.people_.size()));
      Person &p = ta.P(x), &q = tb.P(y); const int pa = ta.age(p), qa = tb.age(q);
      if (!ta.resident(p) || !tb.resident(q) || qa < 20 || qa > 60 || q.mother >= 0 || q.father >= 0) continue;
      if (pa >= qa + 20 && pa <= qa + 40 && couldBeParent(p.folk, q.folk) && q.birthDay - p.birthDay >= 19 * kDaysPerYear && !(q.folk == Folk::Orc && p.female)) {  // a grown child who moved away
        const Id m = mirror(a, x, b, 1); Person& c = tb.P(y); (p.female ? c.mother : c.father) = m; tb.P(m).children.push_back(y); const Id g = mirror(b, y, a, 0); ta.P(x).children.push_back(g); (ta.P(x).female ? ta.P(g).mother : ta.P(g).father) = x;
      } else if (std::abs(pa - qa) <= 12 && pa >= 20 && p.mother < 0 && p.father < 0 && p.folk == q.folk && folkInfo(p.folk).shares) {  // brothers and sisters, whose mother is long dead
        ta.people_.emplace_back(); Person& mum = ta.people_.back(); const Id mid = static_cast<Id>(ta.people_.size()) - 1; mum.id = mid; mum.soul = (static_cast<int32_t>(a) << 20) | mid; mum.livesIn = static_cast<int16_t>(a);
        mum.folk = p.folk; mum.given = folkGiven(p.folk, true, rng_); mum.family = mum.born = p.born; mum.female = true; mum.alive = false; mum.inTown = false; mum.birthDay = std::min(p.birthDay, q.birthDay) - 26 * kDaysPerYear; mum.deathDay = std::min(ta.today() - 300, mum.birthDay + 60 * kDaysPerYear);
        ta.P(x).mother = mid; q.born = p.born; if (q.partner < 0 || !q.female) { if (q.partner < 0 && q.children.empty() && q.business < 0) q.family = p.born; else q.born = q.family; }
        const Id m = mirror(a, mid, b, 0); tb.P(y).mother = m; mirror(a, x, b, 0); mirror(b, y, a, 0); tb.P(tb.localOf(ta.P(x).soul)).mother = m; ta.P(ta.localOf(tb.P(y).soul)).mother = mid;
      } else continue;
      const Id xb = tb.localOf(ta.P(x).soul), ya = ta.localOf(tb.P(y).soul);
      for (int k = 0; k < 2; ++k) { Rel& r = k ? tb.rel(y, xb) : ta.rel(x, ya); r.affection = rng_.range(28, 80); r.trust = rng_.range(25, 70); r.familiarity = 80; }
      ties_.push_back({ta.P(x).soul, tb.P(y).soul}); ++n;
    }
  }
}

void Region::visits() {
  for (size_t i = 0; i < ties_.size(); ++i) {
    Tie t = ties_[i]; if (rng_.chance(0.5f)) std::swap(t.a, t.b);
    if (!rng_.chance(1.0f / 40)) continue;
    const int from = homeOf(t.a), to = homeOf(t.b); if (from == to) continue;
    if (rng_.chance(wilds_->dread[static_cast<size_t>(from)] * 0.007f)) continue;  // not with those things on the road
    Town& w = at(from); const Id a = w.localOf(t.a), b = at(to).localOf(t.b); if (a < 0 || b < 0) continue;
    if (!canGo(from, w.P(a)) || w.age(w.P(a)) < 18) continue;
    const Person& h = at(to).P(b);
    if (!h.alive) {  // a letter comes instead
      for (size_t e = at(to).events_.size(); e-- > 0;) { const Event ev = at(to).events_[e]; if (ev.kind != Ev::Death || ev.a != b) continue; Memory m; m.event = ev.id; m.blamed = None; m.strength = 1; m.feeling = -0.7f; m.day = w.today(); m.firsthand = false; m.retellings = 1; Tale tale; if (tell(to, m, tale, true)) { tale.day = w.today(); remember(from, a, tale); } break; }
      ties_.erase(ties_.begin() + static_cast<std::ptrdiff_t>(i--)); continue;
    }
    if (!h.inTown || h.player) continue;
    std::vector<Id> party{a}; const Person& p = w.P(a);
    if (p.bond == Bond::Married && p.partner >= 0 && canGo(from, w.P(p.partner)) && w.P(p.partner).household == p.household && rng_.chance(0.45f)) {
      party.push_back(p.partner); for (Id c : w.houseOf(p).members) if (w.age(w.P(c)) >= 3 && w.age(w.P(c)) < 14 && canGo(from, w.P(c)) && party.size() < 5) party.push_back(c);
      bool left = false; for (Id c : w.houseOf(p).members) if (w.age(w.P(c)) < 14 && std::find(party.begin(), party.end(), c) == party.end()) left = true;
      if (left) party.resize(1);
    }
    send(Errand::Kin, from, to, party, t.b, {});
  }
}

// On Marketday, village people walk to the nearest town with a proper market.
void Region::marketDay() {
  for (int i = 0; i < size(); ++i) {
    if (sites_[static_cast<size_t>(i)].kind == SiteKind::City) continue;
    int to = -1, best = 270; for (int k = 0; k < size(); ++k) { const SiteKind s = sites_[static_cast<size_t>(k)].kind; if (k == i || s == SiteKind::Village || (sites_[static_cast<size_t>(i)].kind == SiteKind::Town && s != SiteKind::City)) continue; const int m = minutesBetween(i, k); if (m > 0 && m < best) { best = m; to = k; } }
    if (to < 0) continue;
    std::vector<Id> go; const Town& w = town(i);
    for (const Person& p : w.people()) {
      if (go.size() >= 12 || !canGo(i, p) || w.age(p) < 18 || w.age(p) > 65) continue;
      const Household& h = w.houseOf(p); const float need = (h.clothesWear > 60 || h.toolWear > 60) && h.coin > 80 ? 0.06f : 0;
      if (rng_.chance((0.02f + need + 0.02f * p.trait[Openness]) * (1 - wilds_->dread[static_cast<size_t>(i)] * 0.007f))) go.push_back(p.id);
    }
    for (Id p : go) send(Errand::Market, i, to, {p}, 0, {});
  }
}

// ---------------------------------------------------------------- moving house

int Region::bestMove(int from, Id household) {
  const Town& w = town(from); const Household& h = w.households()[static_cast<size_t>(household)]; int to = -1; float top = 1.5f;
  for (int k = 0; k < size(); ++k) {
    if (k == from || minutesBetween(from, k) < 0) continue;
    const Town& d = town(k); int homes = 0, jobs = 0, coming = 0;
    for (const Place& pl : d.places()) if (pl.kind == PlaceKind::House && pl.usable() && pl.household < 0 && !pl.yours) ++homes;
    for (const Business& b : d.businesses()) if (b.open) jobs += std::max(0, b.slots - static_cast<int>(b.staff.size()));
    for (const Journey& j : journeys_) if (j.errand == Errand::Moving && j.to == k) ++coming;
    if (homes - coming < 1) continue;
    float s = std::min(static_cast<float>(jobs - 2 * coming), 14.0f) * 0.5f + rng_.range(0, 3);
    for (Id m : h.members) for (const Tie& t : ties_) { const int32_t me = w.P(m).soul; if ((t.a == me && homeOf(t.b) == k) || (t.b == me && homeOf(t.a) == k)) s += 5; }
    if (s > top) { top = s; to = k; }
  }
  return to;
}

void Region::movers() {
  for (int i = 0; i < size(); ++i) {
    Town& w = at(i); std::vector<Id> going; going.swap(w.leaving_);
    const TownStats state = w.stats(); const int own = colonyOf(i); const bool hungry = own >= 0 && w.founder_ ? realm_->list[static_cast<size_t>(own)].hungry > 3 || (state.avgMood < -45 && now_ / kDay - realm_->list[static_cast<size_t>(own)].begun > 20) : state.avgFood < 55 || state.avgMood < -45;  // when a place fails, people go
    if (hungry || (static_cast<int>(now_ / kDay) % kDaysPerWeek == 3 && rng_.chance(0.6f))) {  // someone hears there is work elsewhere
      Id pick = None; int seen = 0;
      for (const Household& h : w.households()) {
        if (h.members.empty() || h.guest) continue;
        int grown = 0, stuck = 0; bool tied = false;
        for (Id m : h.members) { const Person& p = w.P(m); if (p.player || p.away || p.id == w.mayor_) tied = true; if (w.age(p) >= 18) { ++grown; if (hungry ? p.food < 60 || p.mood < -40 : p.business < 0 && w.age(p) < 60 && p.joblessDays > (w.founder_ ? 200 : 30)) ++stuck; } }
        if (!tied && grown > 0 && stuck == grown && rng_.below(++seen) == 0) pick = h.id;
      }
      if (pick >= 0) going.push_back(pick);
    }
    for (Id id : going) {
      const Household& h = w.households()[static_cast<size_t>(id)]; if (h.members.empty()) continue;
      bool ready = true; for (Id m : h.members) { const Person& p = w.P(m); if (!w.resident(p) || p.jailUntilDay > w.today() || p.act.kind == Act::FightFire) ready = false; }
      if (!ready) continue;
      const int to = bestMove(i, id); if (to < 0) { if (rng_.chance(0.15f)) w.leaveTown(id, ""); continue; }  // or beyond the edge of the map
      send(Errand::Moving, i, to, h.members, 0, {});
    }
  }
}

void Region::migrate(int src, Id household, int dst) {
  Town &a = at(src), &b = at(dst); const std::vector<Id> all = a.households_[static_cast<size_t>(household)].members; if (all.empty()) return;
  const Household old = a.households_[static_cast<size_t>(household)];
  const Id home = b.findHome(static_cast<int>(all.size())), hh = b.newHousehold(home, old.coin), gate = b.findPlace(PlaceKind::Gate, None);
  { Household& h = b.households_[static_cast<size_t>(hh)]; for (int g = 0; g < kGoods; ++g) h.pantry[g] = old.pantry[g]; h.clothesWear = old.clothesWear; h.toolWear = old.toolWear; h.furnitureWear = old.furnitureWear; }
  std::vector<Id> here; for (Id i : all) here.push_back(mirror(src, i, dst, 2));
  auto local = [&](Id i) { return i < 0 ? static_cast<Id>(None) : b.localOf(a.P(i).soul); };
  for (size_t k = 0; k < all.size(); ++k) {
    const Person& s = a.P(all[k]); Person& p = b.P(here[k]);
    for (Id c : s.children) mirror(src, c, dst, 0);
    p.given = s.given; p.family = s.family; p.house = s.house; p.forebear = s.forebear; p.faction = s.faction; p.rank = s.rank; p.birthDay = s.birthDay; p.folk = s.folk; p.hobby = s.hobby; p.dream = s.dream; p.dreamDay = s.dreamDay; for (int i = 0; i < kBizKinds; ++i) p.skill[i] = s.skill[i];
    p.food = 60; p.rest = 50; p.social = s.social; p.joy = s.joy; p.faith = s.faith; p.mood = s.mood; p.health = s.health; p.illness = s.illness; p.injury = s.injury; p.pregnantUntil = s.pregnantUntil; p.unbornFather = local(s.unbornFather);
    if (s.unbornFather >= 0 && p.unbornFather < 0) p.unbornFather = mirror(src, s.unbornFather, dst, 0);
    p.mother = mirror(src, s.mother, dst, 1); p.father = mirror(src, s.father, dst, 1); p.children.clear(); for (Id c : s.children) p.children.push_back(local(c));
    p.partner = None; p.bond = Bond::None;
    if (s.partner >= 0 && a.P(s.partner).household == household) { p.partner = local(s.partner); p.bond = s.bond; p.bondDay = s.bondDay; }
    p.business = None; p.joblessDays = 0; p.unhappyDays = 0; p.homelessDays = 0; p.jailUntilDay = 0; p.wantedFor = None; p.visitor = p.away = false; p.inTown = true; p.livesIn = static_cast<int16_t>(dst); p.errand = Errand::None; p.host = p.lodging = None;
    p.household = None; b.joinHousehold(p.id, hh);
    p.act = {}; p.act.place = gate; b.L(gate).occupants.push_back(p.id); p.from = None; p.departT = p.arriveT = p.settledT = b.now_; b.scheduleWake(p, b.now_ + 2);
    for (const Rel& r : s.rels) { const Id o = local(r.other); if (o < 0 || o == p.id) continue; Rel& n = b.rel(p.id, o); const Id keep = n.other; n = r; n.other = keep; }
    p.life.clear(); std::vector<Tale> tales; Tale t;
    for (const LifeNote& l : s.life) { Memory m; m.event = l.event; const Event* e = a.findEvent(l.event); if (!e) continue; m.blamed = e->a; if (tell(src, m, t, true)) { const int32_t id = record(dst, t); if (id >= 0) p.life.push_back({id}); } }
    p.memories.clear(); for (const Memory& m : s.memories) if (tell(src, m, t, false)) tales.push_back(t);
    for (const Tale& q : tales) remember(dst, p.id, q);
    // Whoever they leave behind is somebody to visit.
    int kept = 0; for (const Rel& r : s.rels) { const Person& o = a.P(r.other); if (kept < 4 && a.age(s) >= 16 && o.alive && a.resident(o) && o.household != household && a.age(o) >= 16 && (a.related(s, o) || r.affection > 62)) { ties_.push_back({s.soul, o.soul}); ++kept; mirror(src, o.id, dst, 0); } }
  }
  const int32_t e = b.happen(Ev::Arrived, here[0], here.size() > 1 ? here[1] : None, gate, 0, 1);
  b.events_.back().tale = b.fullName(here[0]) + (all.size() > 1 ? " and family" : "") + " came from " + a.name_ + " to live in " + b.name_;
  for (Id i : here) { b.noteLife(i, e); if (b.P(i).dream == Dream::SeeWorld && b.age(b.P(i)) >= 18) { const int32_t d = b.happen(Ev::DreamCameTrue, i, None, gate, static_cast<float>(Dream::SeeWorld), 1); b.noteLife(i, d); b.chooseDream(b.P(i)); } }
  b.arrivals_ += static_cast<int>(here.size());
  a.leaveTown(household, b.name_);
  for (Id i : all) {
    const int32_t soul = a.P(i).soul; auto it = std::lower_bound(moved_.begin(), moved_.end(), soul, [](const Moved& m, int32_t s) { return m.soul < s; });
    if (it != moved_.end() && it->soul == soul) it->town = static_cast<int16_t>(dst); else moved_.insert(it, {soul, static_cast<int16_t>(dst)});
    for (auto& t : towns_) { const Id l = t->localOf(soul); if (l >= 0) t->P(l).livesIn = static_cast<int16_t>(dst); }
  }
  ties_.erase(std::remove_if(ties_.begin(), ties_.end(), [&](const Tie& t) { return homeOf(t.a) == homeOf(t.b); }), ties_.end());
}

}  // namespace hz
