// Work, trade and money. Goods are made by people's hours from other goods,
// so a gap anywhere in the chain is felt everywhere after it.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

const GoodInfo& goodInfo(Good g) {
  static const GoodInfo t[kGoods] = {{"grain", 2, 0}, {"flour", 3, 0}, {"bread", 4, 1}, {"vegetables", 2.5f, 0.7f}, {"livestock", 30, 0}, {"meat", 7, 1.5f}, {"fish", 5, 1.1f}, {"ale", 3, 0},
    {"wood", 2, 0}, {"iron", 12, 0}, {"tools", 40, 0}, {"wool", 6, 0}, {"cloth", 16, 0}, {"clothes", 45, 0}, {"herbs", 4, 0}, {"medicine", 18, 0}, {"furniture", 60, 0}, {"fine goods", 50, 0}};
  return t[static_cast<int>(g)];
}

namespace {
struct Recipe { int slots; Good out; float perHour; Good in; float inPer; Good out2; float perHour2; };
constexpr Good N = Good::Count;
// indexed by BizKind; Count means "nothing"
const Recipe kRecipe[kBizKinds] = {
  {8, Good::Grain, 2.0f, N, 0, Good::Vegetables, 1.2f},      // Farm
  {6, Good::Livestock, 0.15f, N, 0, Good::Wool, 0.55f},      // Pasture
  {3, Good::Flour, 13, Good::Grain, 1, N, 0},                // Mill
  {3, Good::Bread, 12, Good::Flour, 0.75f, N, 0},            // Bakery
  {3, Good::Meat, 5, Good::Livestock, 0.125f, N, 0},         // Butcher
  {6, Good::Fish, 1.7f, N, 0, N, 0},                         // Fishery
  {7, Good::Ale, 5, Good::Grain, 0.35f, N, 0},               // Tavern
  {8, Good::Wood, 3.6f, N, 0, N, 0},                         // Woodcutter
  {4, Good::Tools, 0.17f, Good::Iron, 0.6f, N, 0},           // Smithy
  {16, Good::Iron, 0.62f, N, 0, N, 0},                       // Mine
  {6, Good::Cloth, 0.62f, Good::Wool, 1.2f, N, 0},           // Weaver
  {5, Good::Clothes, 0.24f, Good::Cloth, 1.2f, N, 0},        // Tailor
  {5, Good::Furniture, 0.14f, Good::Wood, 6, N, 0},          // Carpenter
  {3, Good::Medicine, 0.45f, N, 0, N, 0},                    // Apothecary
  {5, N, 0, N, 0, N, 0},                                     // Store
  {8, N, 0, N, 0, N, 0}, {5, N, 0, N, 0, N, 0}, {10, N, 0, N, 0, N, 0}, {4, N, 0, N, 0, N, 0}, {3, N, 0, N, 0, N, 0}};
bool fresh(Good g) { return g == Good::Bread || g == Good::Meat || g == Good::Fish || g == Good::Ale; }
float keepHours(Good g) { return fresh(g) ? 18.0f : 60.0f; }
const Recipe& recipe(BizKind k) { return kRecipe[static_cast<int>(k)]; }
}  // namespace

bool Town::makes(const Business& b, Good g) const { return recipe(b.kind).out == g || recipe(b.kind).out2 == g || (g == Good::Luxury && b.kind == BizKind::Store && kind_ == SiteKind::City); }
bool Town::uses(const Business& b, Good g) const { return recipe(b.kind).in == g; }

void Town::setupBusiness(Id place) {
  businesses_.emplace_back();
  Business& b = businesses_.back();
  b.id = static_cast<Id>(businesses_.size()) - 1; b.kind = L(place).kind; b.place = b.workplace = place;
  L(place).business = b.id;
  const Recipe& r = recipe(b.kind);
  const bool primary = b.kind == BizKind::Farm || b.kind == BizKind::Pasture || b.kind == BizKind::Fishery || b.kind == BizKind::Woodcutter || b.kind == BizKind::Mine;
  const float size = kind_ == SiteKind::Village ? (primary ? 0.75f : 0.5f) : kind_ == SiteKind::City ? (b.kind == BizKind::Store || b.kind == BizKind::Bakery ? 1.0f : b.kind == BizKind::Tavern ? 1.2f : 1.4f) : 1.0f;  // a village smithy is one smith and a helper
  b.slots = static_cast<int16_t>(std::max(2.0f, static_cast<float>(r.slots) * size + 0.5f)); b.coin = inRegion_ ? 200 + 75 * static_cast<float>(b.slots) : 500;
  const float known = inRegion_ ? 1.0f : 5.0f;
  b.civic = b.kind == BizKind::Temple || b.kind == BizKind::Watch || b.kind == BizKind::Hall || b.kind == BizKind::School || b.kind == BizKind::Builder;
  if (r.out != N) { b.stock[static_cast<int>(r.out)] = r.perHour * static_cast<float>(b.slots) * 24; demand_[static_cast<int>(r.out)] += r.perHour * static_cast<float>(b.slots) * known; }
  if (r.out2 != N) { b.stock[static_cast<int>(r.out2)] = r.perHour2 * static_cast<float>(b.slots) * 24; demand_[static_cast<int>(r.out2)] += r.perHour2 * static_cast<float>(b.slots) * known; }
  if (r.in != N) b.stock[static_cast<int>(r.in)] = r.perHour * r.inPer * static_cast<float>(b.slots) * 16;
  if (r.in != N && inRegion_) demand_[static_cast<int>(r.in)] += r.perHour * r.inPer * static_cast<float>(b.slots) * 5;  // so carts know from the first day what the workshops need
  if (b.kind == BizKind::Store) b.stock[static_cast<int>(Good::Luxury)] = 20;
  auto outdoors = [&](PlaceKind k) {  // each farm takes its own field where it can
    Id best = None; int bd = 1 << 20;
    for (const Place& pl : places_) if (pl.kind == k) {
      int d = reach(place, pl.id);
      for (const Business& o : businesses_) if (o.id != b.id && o.workplace == pl.id) d += 50;
      if (d < bd) { bd = d; best = pl.id; }
    }
    if (best >= 0) b.workplace = best;
  };
  if (b.kind == BizKind::Farm) outdoors(PlaceKind::Field);
  if (b.kind == BizKind::Pasture) outdoors(PlaceKind::Meadow);
  if (b.kind == BizKind::Fishery) outdoors(PlaceKind::Riverbank);
  if (b.kind == BizKind::Woodcutter) outdoors(PlaceKind::Woods);
}

void Town::setShift(Person& p, const Business& b) {
  int n = 0; for (Id s : b.staff) if (s != p.id && s < p.id) ++n;
  int s = hm(8), e = hm(17);
  switch (b.kind) {
    case BizKind::Bakery: s = hm(4, 30); e = hm(13); break;
    case BizKind::Farm: case BizKind::Pasture: s = hm(6, 15); e = hm(15, 30); break;
    case BizKind::Fishery: s = hm(5, 15); e = hm(14); break;
    case BizKind::Tavern: if (n % 2) { s = hm(10); e = hm(18); } else { s = hm(15); e = hm(23, 30); } break;
    case BizKind::Watch: { int k = n % 3; s = hm(6 + k * 8); e = s + hm(8); break; }
    case BizKind::Temple: s = hm(7) + (n % 2) * hm(3); e = s + hm(8); break;
    case BizKind::School: s = hm(7, 45); e = hm(14, 30); break;
    case BizKind::Mine: case BizKind::Woodcutter: s = hm(7); e = hm(16); break;
    default: break;
  }
  int jitter = p.id * 7 % 21 - 10;
  p.shiftStart = static_cast<int16_t>(s + jitter); p.shiftEnd = static_cast<int16_t>(e + jitter);
}

void Town::hire(Id person, Id business) {
  Person& p = P(person);
  if (p.business >= 0) leaveJob(person, Ev::Quit);
  Business& b = B(business);
  p.business = business; p.jobDay = today(); p.joblessDays = 0;
  b.staff.push_back(person);
  setShift(p, b);
  if (wakeRing_.empty() || p.settledT == 0) return;
  if (!people_.empty() && P(person).act.place >= 0) {  // not during founding
    int32_t e = happen(Ev::Hired, person, b.owner >= 0 && b.owner != person ? b.owner : None, b.place, 0, 0); noteLife(person, e);
  }
}

void Town::leaveJob(Id person, Ev how) {
  Person& p = P(person);
  if (p.business < 0) return;
  Business& b = B(p.business);
  b.staff.erase(std::remove(b.staff.begin(), b.staff.end(), person), b.staff.end());
  p.business = None; p.joblessDays = 0;
  if (p.alive && p.inTown && how != Ev::Count) { int32_t e = happen(how, person, b.owner >= 0 && b.owner != person ? b.owner : None, b.place, 0, how == Ev::LaidOff ? 1 : 0); noteLife(person, e); }
  if (b.owner == person) pickHeir(b, p);
}

void Town::pickHeir(Business& b, const Person& late) {
  b.owner = None;
  Id best = None; float bs = -1e9f;
  auto consider = [&](Id i, float bonus) {
    const Person& q = P(i);
    if (!q.alive || !q.inTown || q.visitor || q.id == late.id || ageOn(q, today()) < 18 || ageOn(q, today()) > 72) return;
    for (const Business& o : businesses_) if (o.id != b.id && o.owner == i) return;
    float s = bonus + q.skill[static_cast<int>(b.kind)] + q.trait[Ambition] * 12;
    if (s > bs) { bs = s; best = i; }
  };
  if (!b.civic) { for (Id c : late.children) consider(c, 60); if (late.partner >= 0) consider(late.partner, 40); }
  for (Id s : b.staff) consider(s, 10);
  if (best < 0) return;
  b.owner = best;
  if (P(best).business != b.id) { if (P(best).business >= 0) leaveJob(best, Ev::Quit); hire(best, b.id); }
  if (!late.alive || !b.civic) { int32_t e = happen(Ev::Inherited, best, late.id, b.place, 0, 2); noteLife(best, e); }
}

void Town::workHours(Person& p, float hours) {
  if (p.business < 0) return;
  Business& b = B(p.business);
  const Recipe& r = recipe(b.kind);
  float& sk = p.skill[static_cast<int>(b.kind)];
  sk = clampf(sk + hours * 0.022f * (1 + 0.4f * p.trait[Diligence]) * (1 - sk / 105), 0, 100);
  float eff = (0.6f + sk * 0.008f) * (1 + p.mood * 0.0015f) * (ageOn(p, today()) < 18 ? 0.6f : 1.0f);
  b.hoursToday += hours;
  if (r.out != N) {
    float rate = r.perHour, extra = r.perHour2;
    if (b.kind == BizKind::Farm) { const float f[4] = {0.8f, 1.2f, 1.65f, 0.4f}; float k = f[static_cast<int>(dateOf(now_).season)] * harvest_; rate *= k; extra *= k; }
    if (b.stock[static_cast<int>(r.out)] > r.perHour * static_cast<float>(b.slots) * keepHours(r.out)) rate = 0;  // the storeroom is full, so they tidy it
    float made = rate * hours * eff;
    if (r.in != N) { float& in = b.stock[static_cast<int>(r.in)]; made = std::min(made, in / r.inPer); in -= made * r.inPer; }
    b.stock[static_cast<int>(r.out)] += made;
    if (r.out2 != N && b.stock[static_cast<int>(r.out2)] < r.perHour2 * static_cast<float>(b.slots) * 60) b.stock[static_cast<int>(r.out2)] += extra * hours * eff;
  }
  float pay = hours * 3.0f * (0.7f + sk * 0.006f) * (ageOn(p, today()) < 18 ? 0.5f : 1.0f);
  if (b.civic) { pay *= clampf(treasury_ / (1500 * scale_), 0.4f, 1.1f); treasury_ -= pay; } else { pay *= b.wage; b.coin -= pay; }
  houseOf(p).coin += pay; p.earnedToday += pay;
  if (raising_ >= 0 && b.kind == BizKind::Builder) laid_ += hours * eff;
}

Id Town::findSeller(Good g, Id near) const {
  Id best = None; float bs = 1e9f;
  for (const Business& b : businesses_) {
    if (!b.open || b.stock[static_cast<int>(g)] < 1 || !L(b.place).usable()) continue;
    if (recipe(b.kind).in == g) continue;  // that stock is for their own use
    float d = near >= 0 ? static_cast<float>(reach(near, b.place)) : 0;
    d -= std::min(b.stock[static_cast<int>(g)], 60.0f) * 0.02f;
    if (d < bs) { bs = d; best = b.id; }
  }
  return best;
}

bool Town::buyFor(Household& h, Good g, float qty) {
  Id s = findSeller(g, h.home);
  if (s < 0 || qty <= 0) return false;
  Business& b = B(s); const int i = static_cast<int>(g);
  qty = std::min({qty, b.stock[i], h.coin / price_[i]});
  if (qty < 0.2f) return false;
  float cost = qty * price_[i];
  h.coin -= cost; b.coin += cost * (1 - taxRate_); treasury_ += cost * taxRate_; b.soldToday += cost;
  b.stock[i] -= qty; sold_[i] += qty;
  if (goodInfo(g).ration > 0 || g == Good::Wood) h.pantry[i] += qty;
  return true;
}

float Town::rations(const Household& h) const {
  float r = 0; for (int g = 0; g < kGoods; ++g) r += h.pantry[g] * goodInfo(static_cast<Good>(g)).ration; return r;
}

float Town::consumeFood(Household& h, float need) {
  float got = 0;
  for (int pass = 0; pass < 4 && got < need - 0.001f; ++pass) {  // a bit of everything, most plentiful first
    int best = -1; float most = 0.01f;
    for (int g = 0; g < kGoods; ++g) { float r = h.pantry[g] * goodInfo(static_cast<Good>(g)).ration; if (r > most) { most = r; best = g; } }
    if (best < 0) break;
    float take = std::min(need - got, most); h.pantry[best] -= take / goodInfo(static_cast<Good>(best)).ration; got += take;
  }
  return got;
}

void Town::dailyHouseholds() {
  const Date d = dateOf(now_);
  bool sold[kGoods] = {};  // things nobody here sells are still wanted, and traders notice
  if (inRegion_) for (int g = 0; g < kGoods; ++g) sold[g] = findSeller(static_cast<Good>(g), None) >= 0;
  for (Household& h : households_) {
    if (h.members.empty() || h.guest) continue;
    if (inRegion_) {
      if (h.clothesWear > 70 && !sold[static_cast<int>(Good::Clothes)]) missed_[static_cast<int>(Good::Clothes)] += 0.06f;
      if (h.toolWear > 70 && !sold[static_cast<int>(Good::Tools)]) missed_[static_cast<int>(Good::Tools)] += 0.06f;
      if (h.furnitureWear > 70 && !sold[static_cast<int>(Good::Furniture)]) missed_[static_cast<int>(Good::Furniture)] += 0.05f;
      if (h.coin > 700 && !sold[static_cast<int>(Good::Luxury)]) missed_[static_cast<int>(Good::Luxury)] += 0.05f;
      if (h.pantry[static_cast<int>(Good::Wood)] < 8 && !sold[static_cast<int>(Good::Wood)]) missed_[static_cast<int>(Good::Wood)] += 2;
      for (Good f : {Good::Bread, Good::Vegetables, Good::Fish, Good::Meat}) if (!sold[static_cast<int>(f)]) missed_[static_cast<int>(f)] += static_cast<float>(h.members.size()) * (rations(h) < static_cast<float>(h.members.size()) * 2 ? 0.5f : 0.12f);
    }
    float n = static_cast<float>(h.members.size());
    h.clothesWear = clampf(h.clothesWear + n * 0.36f, -60, 200); h.toolWear = clampf(h.toolWear + 0.45f, -60, 200); h.furnitureWear = clampf(h.furnitureWear + 0.3f, -60, 200);
    float burn = d.season == Season::Winter ? 1.6f : d.season == Season::Summer ? 0.35f : 0.8f;
    float& wood = h.pantry[static_cast<int>(Good::Wood)];
    if (wood >= burn) wood -= burn; else { wood = 0; if (d.season == Season::Winter) for (Id q : h.members) P(q).health = std::max(20.0f, P(q).health - 0.4f); }
    if (h.pantry[static_cast<int>(Good::Fish)] > n * 3) h.pantry[static_cast<int>(Good::Fish)] *= 0.93f;  // spoils
    if (h.pantry[static_cast<int>(Good::Vegetables)] > n * 6) h.pantry[static_cast<int>(Good::Vegetables)] *= 0.96f;
    const bool players = player_ >= 0 && P(player_).household == h.id, gone = players && h.members.size() == 1 && !P(player_).inTown;  // an empty purse kept for them in a town they left
    const float spared = players ? 400.0f : 100.0f;
    if (h.coin > spared) { float dues = (h.coin - spared) * 0.022f; h.coin -= dues; treasury_ += dues * 0.4f; }  // rent, dues and small comforts
    if (h.coin < 8 && treasury_ > 300 && !gone) { h.coin += 4; treasury_ -= 4; }
    bool lost = h.home < 0 || (!L(h.home).usable() && L(h.home).fire <= 0);
    if (lost) { rehome(h); for (Id q : h.members) if (h.home < 0) ++P(q).homelessDays; else P(q).homelessDays = 0; }
  }
}

// Workshops buy what they need from each other before dawn.
void Town::restock() {
  for (Business& b : businesses_) {
    const Recipe& r = recipe(b.kind);
    if (!b.open || r.in == N) continue;
    const int in = static_cast<int>(r.in);
    float want = r.perHour * r.inPer * static_cast<float>(std::max<size_t>(1, b.staff.size())) * 14;
    // Do not pile up material for goods nobody is buying.
    if (b.stock[static_cast<int>(r.out)] > r.perHour * static_cast<float>(b.slots) * keepHours(r.out)) want *= 0.3f;
    for (int guard = 0; guard < 4 && b.stock[in] < want && b.coin > 5; ++guard) {
      Id s = findSeller(r.in, b.place); if (s < 0) break;
      Business& q = B(s); float unit = price_[in] * 0.92f;
      float qty = std::min({want - b.stock[in], q.stock[in], b.coin * 0.7f / unit});
      if (qty < 0.05f) break;
      b.coin -= qty * unit; q.coin += qty * unit * (1 - taxRate_ * 0.4f); treasury_ += qty * unit * taxRate_ * 0.4f; q.soldToday += qty * unit; q.stock[in] -= qty; b.stock[in] += qty; sold_[in] += qty;
    }
    if (inRegion_ && b.stock[in] < want * 0.5f) missed_[in] += want * 0.3f;
  }
}

void Town::updatePrices() {
  for (int g = 0; g < kGoods; ++g) {
    demand_[g] = demand_[g] * 0.95f + (sold_[g] + missed_[g]) * 0.05f; sold_[g] = missed_[g] = 0;
    float stock = 0;
    for (const Business& b : businesses_) if (b.open && recipe(b.kind).in != static_cast<Good>(g)) stock += b.stock[g];
    float base = goodInfo(static_cast<Good>(g)).base, ideal = demand_[g] * (fresh(static_cast<Good>(g)) ? 2.0f : 6.0f) + 1;  // fresh food is not hoarded
    if (g == static_cast<int>(Good::Herbs)) continue;
    float push = clampf(1 - stock / ideal, -0.8f, 1);
    price_[g] = clampf(price_[g] * (1 + 0.035f * push) + (base - price_[g]) * 0.02f, base * (g <= static_cast<int>(Good::Bread) ? 0.85f : 0.7f), base * (g == static_cast<int>(Good::Luxury) ? 1.2f : 3.5f));
  }
  if (founder_) return;  // whoever started it sets the tax
  float target = 3500 * scale_;  // the council nudges taxes toward a sound treasury
  taxRate_ = clampf(taxRate_ + (treasury_ < target ? 0.002f : -0.002f), 0.04f, 0.30f);
}

// Traders carry surplus out and scarce things in, once a week.
void Town::caravan() {
  const float port = kind_ == SiteKind::City && inRegion_ ? 0.78f : 0.62f;  // ships pay better than pack mules
  // Inside a region most trade goes by cart between settlements; distant merchants charge more.
  const float scarce = inRegion_ ? 1.6f : 1.25f, dear = inRegion_ ? 1.5f : 1.2f;
  const bool brings = !inRegion_ || kind_ == SiteKind::City;  // only the city is on their road
  Id store = None; for (const Business& b : businesses_) if (b.kind == BizKind::Store && b.open) store = b.id;
  float traded = 0;
  for (Business& b : businesses_) {
    const Recipe& r = recipe(b.kind);
    if (!b.open) continue;
    for (Good o : {r.out, r.out2}) {
      if (o == N || o == Good::Ale) continue;
      const int g = static_cast<int>(o); float base = goodInfo(o).base, week = r.perHour * static_cast<float>(b.slots) * 30;
      if (o == r.out2) week = r.perHour2 * static_cast<float>(b.slots) * 30;
      const float keep = inRegion_ && fresh(o) ? 0.3f : 0.6f;  // salted or smoked for the journey
      if (b.stock[g] > week * keep) {
        float q = (b.stock[g] - week * keep) * 0.7f, v = q * base * port;
        b.stock[g] -= q; b.coin += v * 0.9f; traded += v; b.soldToday += v;
      } else if (brings && b.stock[g] < demand_[g] * 1.0f && price_[g] > base * scarce && b.coin > 40) {
        float unit = base * dear, q = std::min(demand_[g] * 5, b.coin * 0.5f / unit);
        b.stock[g] += q; b.coin -= q * unit; traded += q * unit;
      }
    }
    if (r.in != N && b.stock[static_cast<int>(r.in)] < r.perHour * r.inPer * 8 && b.coin > 60) {
      const int g = static_cast<int>(r.in); float unit = goodInfo(r.in).base * (inRegion_ && kind_ != SiteKind::City ? dear : 1.25f), q = std::min(r.perHour * r.inPer * (inRegion_ ? 22 * static_cast<float>(std::max<size_t>(3, b.staff.size())) : 60.0f), b.coin * 0.4f / unit);
      b.stock[g] += q; b.coin -= q * unit; traded += q * unit;
    }
  }
  if (store >= 0 && brings) {
    Business& s = B(store); s.coin += traded * 0.03f;
    float& lux = s.stock[static_cast<int>(Good::Luxury)]; float q = std::min(std::max(0.0f, 30 * scale_ - lux), std::max(0.0f, s.coin - 100) / 38); lux += q; s.coin -= q * 38;
  }
  Id e = happen(Ev::Caravan, None, None, findPlace(PlaceKind::Square, None), traded, 0); (void)e;
}

void Town::closeBusiness(Business& b) {
  int32_t e = happen(Ev::Closed, b.owner, None, b.place, 0, 2); if (b.owner >= 0) noteLife(b.owner, e);
  witness(e, b.place);
  b.open = false; b.closedDay = today();
  Id owner = b.owner; b.owner = None;
  std::vector<Id> st = b.staff;
  for (Id s : st) if (s != owner) leaveJob(s, Ev::LaidOff);
  if (owner >= 0 && P(owner).business == b.id) leaveJob(owner, Ev::Count);
  if (b.coin > 0 && owner >= 0) houseOf(P(owner)).coin += b.coin;
  b.coin = 0;
}

void Town::manageBusinesses() {
  const int day = today();
  if (!founder_ && treasury_ > 5000 * scale_) { const float share = (treasury_ - 5000 * scale_) * 0.25f; treasury_ -= share; crown_ += share; }  // the crown takes its share
  for (Business& b : businesses_) {
    b.incomeAvg = b.incomeAvg * 0.7f + b.soldToday / 7 * 0.3f; b.soldToday = 0; b.hoursToday = 0;
    if (!b.open) {  // an empty shop is somebody's chance
      const bool backed = inRegion_ && treasury_ > 900 * scale_;  // the council would rather lend than see it stand empty
      Id best = None; float bs = backed ? 5 : 30;
      for (const Person& p : people_) {
        int a = ageOn(p, day);
        if (!p.alive || !p.inTown || p.player || p.visitor || a < 21 || a > 60 || (!backed && houseOf(p).coin < 260)) continue;
        bool owns = false; for (const Business& o : businesses_) if (o.owner == p.id) owns = true;
        if (owns) continue;
        float s = p.skill[static_cast<int>(b.kind)] + p.trait[Ambition] * 25 + (p.dream == Dream::OwnBusiness ? 35.0f : 0.0f) + rng_.range(0, 10) - 20;
        if (s > bs) { bs = s; best = p.id; }
      }
      if (best >= 0 && day - b.closedDay > 14 && L(b.place).usable()) {
        float stake = std::min(400.0f, houseOf(P(best)).coin * 0.6f);
        houseOf(P(best)).coin -= stake; if (backed && stake < 250) { treasury_ -= 250 - stake; stake = 250; }
        b.coin = stake; b.open = true; b.owner = best; b.troubledWeeks = 0;
        hire(best, b.id);
        if (b.kind != BizKind::Tavern && b.kind != BizKind::Mine) { b.name = P(best).family + "'s " + placeKindName(b.kind); L(b.place).name = b.name; }
        int32_t e = happen(Ev::Opened, best, None, b.place, 0, 2); noteLife(best, e);
      }
      continue;
    }
    if (b.owner < 0 && !b.staff.empty()) { Person nobody; pickHeir(b, nobody); }
    if (b.civic) continue;
    b.wage = clampf(b.wage + (b.coin > 700 ? 0.05f : b.coin < 250 ? -0.07f : 0.0f), 0.6f, 1.25f);
    if (b.owner >= 0) {
      Household& oh = houseOf(P(b.owner));
      if (b.coin > 700) { float d = (b.coin - 700) * 0.4f; b.coin -= d; oh.coin += d; }
      if (b.coin < 60 && oh.coin > 200) { float d = std::min(150.0f, oh.coin * 0.3f); b.coin += d; oh.coin -= d; }
    } else if (b.coin > 700) { float d = (b.coin - 700) * 0.4f; b.coin -= d; const float kept = founder_ ? d * std::min(1.0f, taxRate_ * 3) : d; treasury_ += kept; crown_ += d - kept; }  // a new place buys what it lacks from the city
    if (b.coin < 80 && treasury_ > 800 && (b.kind == BizKind::Mill || b.kind == BizKind::Bakery || b.kind == BizKind::Apothecary || (inRegion_ && b.kind == BizKind::Farm))) { const float help = kind_ == SiteKind::City ? 400.0f : 150.0f; b.coin += help; treasury_ -= help; }  // the council will not let the town go without
    b.troubledWeeks = b.coin < 0 ? b.troubledWeeks + 1 : 0;
    for (size_t cut = inRegion_ ? 1 + b.staff.size() / 4 : 1; cut > 0 && b.coin < -80 && b.staff.size() > 1; --cut) {
      Id worst = None; float ws = 1e9f;
      for (Id s : b.staff) if (s != b.owner && !P(s).player) { const Rel* r = b.owner >= 0 ? findRel(b.owner, s) : nullptr; float v = P(s).skill[static_cast<int>(b.kind)] + (r ? r->affection * 0.5f : 0); if (v < ws) { ws = v; worst = s; } }
      if (worst >= 0) leaveJob(worst, Ev::LaidOff);
    }
    if (b.troubledWeeks > 5) closeBusiness(b);
  }
  // Hiring: owners take the most able person they can stand.
  for (Business& b : businesses_) {
    if (!b.open || static_cast<int>(b.staff.size()) >= b.slots) continue;
    if (!b.civic && b.coin < 220) continue;
    if (b.civic && treasury_ < 600 * scale_) continue;
    Id best = None; float bs = 6;
    for (const Person& p : people_) {
      int a = ageOn(p, day);
      if (!p.alive || !p.inTown || p.player || p.visitor || a < 14 || a > 63 || p.jailUntilDay > day || p.illness > 0.5f) continue;
      if (p.business >= 0 && (p.unhappyDays < 40 || p.business == b.id || B(p.business).owner == p.id)) continue;
      float s = p.skill[static_cast<int>(b.kind)] + 10 + p.trait[Diligence] * 10 + rng_.range(0, 14);
      if (b.owner >= 0) { const Rel* r = findRel(b.owner, p.id); if (r) s += r->affection * 0.35f + r->trust * 0.25f; if (related(P(b.owner), p)) s += 18; if (r && r->affection < -45) s = 0; }
      if (houseOf(p).coin > 900) s -= 25;
      if (s > bs) { bs = s; best = p.id; }
    }
    if (best >= 0) hire(best, b.id);
  }
}

}  // namespace hz
