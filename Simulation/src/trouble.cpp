// Crime, the watch, and fire.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

void Town::commitTheft(Person& p, Id place) {
  Id bid = L(place).business;
  if (bid < 0) return;
  Business& b = B(bid);
  float loot = std::floor(clampf(b.coin * 0.25f, 0, 25 + static_cast<float>(mix64(static_cast<uint64_t>(p.id) * 131u + static_cast<uint64_t>(now_)) % 70)));  // whatever was to hand
  if (loot < 3) return;
  b.coin -= loot; houseOf(p).coin += loot; ++thefts_;
  int32_t e = happen(Ev::Theft, p.id, b.owner, place, loot, 2);
  std::vector<Id> here = L(place).occupants; bool caught = false;
  for (Id i : here) {
    if (i == p.id || !awakeHere(P(i), place) || !rng_.chance(0.35f)) continue;
    const Rel* r = findRel(i, p.id);
    if (r && r->affection > 70 && P(i).trait[Honesty] < 0) continue;  // a loyal friend saw nothing
    learn(P(i), e, p.id, None, 0, 0.95f);
    if (P(i).business >= 0 && B(P(i).business).kind == BizKind::Watch) caught = true;
  }
  if (b.owner >= 0) learn(P(b.owner), e, None, None, 0, 0.9f);  // finds the coin gone, not who took it
  if (caught) arrest(p, e);
}

void Town::arrest(Person& c, int32_t event) {
  for (Event& ev : events_) if (ev.id == event) ev.closed = true;
  const Event ev = *findEvent(event);
  int32_t e = happen(Ev::Arrest, c.id, None, findPlace(PlaceKind::Watch, None), static_cast<float>(event), 2); noteLife(c.id, e);
  witness(e, c.act.place);
  c.wantedFor = None;
  if (inRegion_ && justice_ && (ev.kind == Ev::Theft || ev.kind == Ev::Fire || ev.kind == Ev::Fight || ev.kind == Ev::Threat || ev.kind == Ev::Murdered || ev.kind == Ev::Attempted || ev.kind == Ev::Extorted)) {  // the court decides the rest. justice.cpp
    if (!c.player) { c.jailUntilDay = today() + 4; scheduleWake(c, std::max(now_ + 3, c.arriveT)); }
    return;
  }
  if (c.player) { Household& h = houseOf(c); float fine = std::min(h.coin, 60.0f); h.coin -= fine; treasury_ += fine; return; }
  Household& h = houseOf(c); float back = std::min(h.coin * 0.5f, ev.kind == Ev::Theft || ev.kind == Ev::Extorted ? ev.amount : 0.0f); h.coin -= back;
  if (ev.b >= 0 && P(ev.b).household >= 0) houseOf(P(ev.b)).coin += back; else treasury_ += back;
  c.jailUntilDay = today() + (ev.kind == Ev::Murdered ? 250 : ev.kind == Ev::Theft ? 6 : 3) + rng_.below(5);
  scheduleWake(c, std::max(now_ + 3, c.arriveT));
}

// The watch acts on what its own members know, right or wrong.
void Town::watchDuty(Person& g) {
  for (size_t i = 0; i < g.memories.size(); ++i) {
    const Memory k = g.memories[i];
    const Event* e = findEvent(k.event);
    if (!e || e->closed || e->origin >= 0 || k.blamed < 0 || k.blamed == g.id || today() - k.day > 40) continue;
    if (e->kind != Ev::Theft && e->kind != Ev::Fire && e->kind != Ev::Fight && e->kind != Ev::Threat && e->kind != Ev::Murdered && e->kind != Ev::Attempted && e->kind != Ev::Extorted) continue;
    Person& c = P(k.blamed);
    if (!c.alive || !c.inTown || c.jailUntilDay > today() || ageOn(c, today()) < 14) continue;
    if (powers_ && c.faction >= 0 && powers_->pocket[static_cast<size_t>(index_)] == c.faction && rng_.chance(0.8f)) continue;  // told to look the other way
    float certain = k.firsthand ? 0.9f : k.blamed == e->a ? 0.30f / static_cast<float>(k.retellings) : 0.06f;
    if (e->kind == Ev::Fight) certain = k.firsthand ? 0.2f : 0;
    if (!rng_.chance(certain)) continue;
    arrest(c, k.event); return;
  }
}

void Town::ignite(Id place, Id culprit) {
  Place& pl = L(place);
  if (pl.outdoor || !pl.built || pl.fire > 0 || pl.damage >= 1) return;
  if (const float w = warded(place); w > 0 && rng_.chance(w)) return;  // it will not catch
  pl.fire = 0.3f; ++fires_;
  Id victim = pl.business >= 0 ? B(pl.business).owner : pl.household >= 0 && !households_[static_cast<size_t>(pl.household)].members.empty() ? households_[static_cast<size_t>(pl.household)].members[0] : None;
  int32_t e = happen(Ev::Fire, culprit, victim, place, 0, 3);
  witness(e, place);
  Id saved = None;
  for (Person& p : people_) {
    if (!p.alive || !p.inTown || p.player) continue;
    int d = p.act.place >= 0 ? reach(p.act.place, place) : 99;
    bool asleep = p.act.kind == Act::Sleep && p.arriveT <= now_;
    if (p.act.place == place && asleep && saved < 0 && rng_.chance(0.35f)) { saved = p.id; p.injury = clampf(p.injury + rng_.range(0.1f, 0.5f), 0, 1); }
    if (d <= (asleep ? 2 : 7)) { learn(p, e, culprit >= 0 && p.act.place == place ? culprit : None, None, 0, 0.9f); interrupt(p, 1 + d / 2 + rng_.below(4)); }
  }
  if (saved >= 0) {
    Id hero = None; float bs = 0.0f;
    for (const Person& p : people_) { if (!p.alive || !p.inTown || p.id == saved || p.player || ageOn(p, today()) < 16 || reach(p.act.place, place) > 3) continue; const Rel* r = findRel(p.id, saved); float s = p.trait[Courage] + (r ? r->affection / 90 : 0) + rng_.range(0, 0.5f); if (s > bs) { bs = s; hero = p.id; } }
    if (hero >= 0) { int32_t r = happen(Ev::Rescue, hero, saved, place, 0, 3); noteLife(hero, r); noteLife(saved, r); witness(r, place); }
  }
}

void Town::fireStep() {
  for (size_t i = 0; i < places_.size(); ++i) {
    Place& pl = places_[i];
    if (pl.fire <= 0) continue;
    int hands = 0;
    for (Id o : pl.occupants) if (P(o).act.kind == Act::FightFire && P(o).arriveT <= now_) ++hands;
    float grow = 0.055f * pl.burns + weather_.wind * 0.03f + weather_.dryness * 0.03f - weather_.rain * 0.06f - static_cast<float>(std::min(hands, 26)) * 0.0044f;
    pl.fire = clampf(pl.fire + grow, 0, 1); pl.damage = clampf(pl.damage + pl.fire * 0.028f, 0, 1);
    for (Id o : std::vector<Id>(pl.occupants)) if (P(o).act.kind == Act::FightFire && P(o).arriveT <= now_ && rng_.chance(0.0025f)) P(o).injury = clampf(P(o).injury + 0.35f, 0, 1);
    if (pl.fire > 0.65f && rng_.chance(0.03f + weather_.wind * 0.05f)) {  // sparks on the wind
      for (Place& n : places_) {
        if (n.outdoor || !n.built || n.id == pl.id || n.fire > 0 || n.damage > 0.9f) continue;
        int dx = std::max({n.tx - pl.tx - pl.tw, pl.tx - n.tx - n.tw, 0}), dy = std::max({n.ty - pl.ty - pl.th, pl.ty - n.ty - n.th, 0});
        if (dx + dy <= 3 && rng_.chance(0.3f)) { ignite(n.id, None); break; }
      }
    }
    if (pl.fire <= 0 || pl.damage >= 1) {
      pl.fire = 0; --fires_;
      int32_t e = happen(Ev::FireOut, None, None, pl.id, pl.damage, 2); witness(e, pl.id);
      for (Id o : std::vector<Id>(pl.occupants)) interrupt(P(o), 2 + o % 9);
      if (pl.household >= 0 && pl.damage >= 0.5f) { Household& h = households_[static_cast<size_t>(pl.household)]; for (float& g : h.pantry) g *= 0.1f; }
    }
  }
}

void Town::igniteBuilding(Id place, Id culprit) { if (place >= 0 && place < static_cast<Id>(places_.size())) ignite(place, culprit); }

void Town::failHarvest(float left) {
  harvest_ = std::min(harvest_, left);
  Id f = findPlace(PlaceKind::Field, None);
  int32_t e = happen(Ev::HarvestFailed, None, None, f, 0, 3);
  for (Business& b : businesses_) if (b.kind == BizKind::Farm) { b.stock[static_cast<int>(Good::Grain)] *= left * 1.25f; b.stock[static_cast<int>(Good::Vegetables)] *= left * 1.25f; for (Id s : b.staff) learn(P(s), e, None, None, 0, 1); }
}

void Town::startFever() {
  feverUntil_ = today() + 35;
  int32_t e = happen(Ev::Fever, None, None, findPlace(PlaceKind::Square, None), 0, 3);
  int n = 0; for (int k = 0; k < 200 && n < 6; ++k) { Person& p = P(static_cast<Id>(rng_.below(static_cast<int>(people_.size())))); if (resident(p) && p.illness <= 0) { p.illness = 0.5f; ++n; learn(p, e, None, None, 0, 1); for (Id q : houseOf(p).members) learn(P(q), e, None, None, 0, 0.9f); } }
}

}  // namespace hz
