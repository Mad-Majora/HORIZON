// Goods between settlements. A shopkeeper loads what is plentiful at home, takes
// it where it is dear, and brings back what home is short of.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
constexpr float kWeight[kGoods] = {1, 1, 0.6f, 1, 7, 1, 1, 2, 4, 3, 3, 1.5f, 2, 2, 0.3f, 0.3f, 14, 1};
constexpr float kWholesale = 0.72f;  // what a shop pays against what it charges
bool food(Good g) { return g == Good::Grain || g == Good::Flour || g == Good::Vegetables || g == Good::Fish || g == Good::Meat; }
bool travels(Good g) { return g != Good::Bread && g != Good::Ale && g != Good::Herbs; }
size_t ix(Good g) { return static_cast<size_t>(g); }
}  // namespace

// Goods held by the people who made them, beyond what the town itself will use.
float Region::spare(int t, Good g) const {
  const Town& w = town(t); float held = 0;
  for (const Business& b : w.businesses()) if (b.open && w.makes(b, g)) held += b.stock[ix(g)];
  return std::max(0.0f, held - w.demand_[ix(g)] * 4) * 0.8f;
}

float Region::wanted(int t, Good g) const {
  const Town& w = town(t); float held = 0;
  for (const Business& b : w.businesses()) if (b.open && !w.uses(b, g)) held += b.stock[ix(g)];
  for (const Journey& j : journeys_) if ((j.stage == Stage::Out && j.to == t) || (j.stage == Stage::Back && j.from == t)) for (const Lot& l : j.cargo) if (l.good == g) held += l.qty;
  return std::max(0.0f, w.demand_[ix(g)] * 9 - held);
}

float Region::loadCart(int from, int to, float room, std::vector<Lot>& lots) const {
  const Town &a = town(from), &b = town(to); const int mins = minutesBetween(from, to); if (mins < 0) return 0;
  float purse = 0, worth = 0; for (const Business& s : b.businesses()) if (s.open && s.kind == BizKind::Store) purse += std::max(0.0f, s.coin - 30) * 0.8f;
  float grant = std::max(0.0f, b.treasury() - 200) * 0.4f;  // a council will pay for food when its shops cannot
  struct Offer { float gain; Good g; float qty; }; std::vector<Offer> offers;
  for (int i = 0; i < kGoods; ++i) {
    const Good g = static_cast<Good>(i); if (!travels(g)) continue;
    const float q = std::min(spare(from, g), wanted(to, g)); if (q < 0.8f) continue;
    if ((g == Good::Fish || g == Good::Meat) && mins > 300) continue;
    const float gain = b.price(g) * kWholesale - a.price(g) * 0.45f - static_cast<float>(mins) * 0.0008f * kWeight[i];
    if (gain > 0) offers.push_back({gain / kWeight[i], g, q});
  }
  std::sort(offers.begin(), offers.end(), [](const Offer& x, const Offer& y) { return x.gain != y.gain ? x.gain > y.gain : x.g < y.g; });
  for (const Offer& o : offers) {
    const float w = kWeight[ix(o.g)], unit = b.price(o.g) * kWholesale; float q = std::min({o.qty, room / w, (purse + (food(o.g) ? grant : 0.0f)) / unit}); if (q < 0.8f) continue;
    room -= q * w; purse -= q * unit; if (purse < 0) { grant += purse; purse = 0; } worth += q * o.gain * w;
    float held = 0; for (const Business& s : a.businesses()) if (s.open && a.makes(s, o.g)) held += s.stock[ix(o.g)];
    for (const Business& s : a.businesses()) if (s.open && a.makes(s, o.g) && held > 0) lots.push_back({static_cast<int16_t>(from), s.id, o.g, q * s.stock[ix(o.g)] / held});
  }
  return worth;
}

void Region::take(std::vector<Lot>& lots) { for (Lot& l : lots) { float& s = at(l.town).B(l.business).stock[ix(l.good)]; l.qty = std::min(l.qty, s); s -= l.qty; } }

void Region::sell(int where, int carter, std::vector<Lot>& lots) {
  Town& w = at(where); std::vector<Lot> left;
  for (Lot l : lots) {
    if (l.town == where) { w.B(l.business).stock[ix(l.good)] += l.qty; continue; }  // came home unsold
    const float unit = w.price(l.good) * kWholesale; Business& maker = at(l.town).B(l.business);
    for (int guard = 0; guard < 6 && l.qty > 0.01f; ++guard) {
      Business* shop = nullptr; for (Business& s : w.businesses_) if (s.open && s.kind == BizKind::Store && s.coin > 25 && (!shop || s.coin > shop->coin)) shop = &s;
      const bool council = !shop && food(l.good) && w.treasury_ > 100;
      if (council) for (Business& s : w.businesses_) if (s.open && (s.kind == BizKind::Store || (!shop && s.kind == BizKind::Tavern))) shop = &s;
      if (!shop) break;
      float& payer = council ? w.treasury_ : shop->coin;
      const float q = std::min(l.qty, std::max(0.05f, (payer - 20) * (guard < 4 ? 0.5f : 1.0f) / unit)), sum = q * unit;
      payer -= sum; shop->stock[ix(l.good)] += q; l.qty -= q; flow_[static_cast<size_t>((l.town * size() + where) * kGoods) + ix(l.good)] += q;
      if (maker.open) { maker.coin += sum * 0.85f; maker.soldToday += sum * 0.85f; } else at(l.town).treasury_ += sum * 0.85f;
      Business* cart = nullptr; for (Business& s : at(carter).businesses_) if (s.open && s.kind == BizKind::Store && (!cart || s.coin < cart->coin)) cart = &s;
      if (cart) cart->coin += sum * 0.15f; else at(carter).treasury_ += sum * 0.15f;
    }
    if (l.qty > 0.05f) left.push_back(l);
  }
  lots.swap(left);
}

void Region::sendCarts() {
  for (int i = 0; i < size(); ++i) {
    const SiteKind kind = sites_[static_cast<size_t>(i)].kind; int out = 0, quiet = 99; const int limit = kind == SiteKind::City ? 6 : kind == SiteKind::Town ? 2 : 1;
    for (const Journey& j : journeys_) if (j.errand == Errand::Trade && j.from == i) { ++out; quiet = std::min(quiet, static_cast<int>((now_ - j.departT) / kDay)); }
    for (; out < limit; ++out) {
      Town& w = at(i); Id driver = None; float ds = -1e9f;  // a shop hand if there is one, or the shopkeeper
      for (const Business& b : w.businesses_) if (b.open && b.kind == BizKind::Store) for (Id s : b.staff) { const Person& p = w.P(s); if (!canGo(i, p) || w.age(p) < 18) continue; float v = (b.owner == s ? -5.0f : 0.0f) + p.trait[Openness] + p.trait[Courage] + rng_.unit(); if (v > ds) { ds = v; driver = s; } }
      if (driver < 0) break;
      const float room = kind == SiteKind::City ? 800.0f : 500.0f; int to = -1; float top = 0; std::vector<Lot> best;
      for (int k = 0; k < size(); ++k) {
        if (k == i) continue;
        const int mins = minutesBetween(i, k); if (mins < 0) continue;
        std::vector<Lot> lots, back; const float v = (loadCart(i, k, room, lots) + 0.8f * loadCart(k, i, room, back) + 6) / (1 + static_cast<float>(mins) / 400);
        if (v > top) { top = v; to = k; best.swap(lots); }
      }
      if (to < 0 || (top < 25 && !rng_.chance(0.12f))) break;  // not worth the road, though they go now and then to keep in touch
      send(Errand::Trade, i, to, {driver}, 0, best);
    }
  }
}

}  // namespace hz
