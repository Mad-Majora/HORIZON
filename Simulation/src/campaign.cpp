// Armies in the Vale: where they march, what they eat, whose gate opens, and what one person can do about it.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string num(float v) { return std::to_string(static_cast<int>(v + 0.5f)); }
constexpr float kEat = 0.12f;                        // what a day's bread for one soldier comes to, measured against what towns keep
constexpr Minute kDawn = 10 * 60;                     // battles begin when there is light enough and everybody has eaten
constexpr const char* kPromised = "You have said where you will be.";
}  // namespace

const char* warRank(int r) { static const char* const n[] = {"soldier", "sergeant", "lieutenant"}; return n[clampi(r, 0, 2)]; }

struct Marshal {
  Region& r; Campaign& w; Strife& s; Rng d{1};
  explicit Marshal(Region& region) : r(region), w(*region.war_), s(*region.strife_) { d.s = w.dice; w.holds.resize(ix(r.size())); }
  ~Marshal() { w.dice = d.s; }
  Marshal(const Marshal&) = delete;
  Marshal& operator=(const Marshal&) = delete;

  Town& T(int i) { return *r.towns_[ix(i)]; }
  Hold& H(int i) { return w.holds[ix(i)]; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  Host* host(int side) { for (Host& h : w.hosts) if (h.side == side) return &h; return nullptr; }
  Host* in(int t) { for (Host& h : w.hosts) if (h.doing != March::Road && h.at == t) return &h; return nullptr; }
  Host* other(int t, int side) { Host* h = host(1 - side); return h && h->doing != March::Road && h->at == t ? h : nullptr; }
  bool walled(int t) const { return r.sites_[ix(t)].kind != SiteKind::Village; }
  float pop(int t) const { return static_cast<float>(r.town(t).stats().population); }
  void say(int t, const std::string& x) { s.words.push_back({today(), static_cast<int16_t>(t), x}); if (s.words.size() > 60) s.words.erase(s.words.begin()); }
  int32_t event(int t, Ev k, Id a, Id b, float amount, int weight) { Town& c = T(t); const Id at = c.findPlace(PlaceKind::Square, None); const int32_t e = c.happen(k, a, b, at, amount, weight); c.witness(e, at); return e; }
  static std::string house(int k) { return causeName(k); }
  static float strength(const Host& h) { return h.men * (0.6f + h.cheer / 150) + static_cast<float>(h.guns) * 20; }
  float leans(int t, int side) const { return r.crownLean(t) * (side ? 1.0f : -1.0f); }
  void sour(int t, int side, float by) { for (Person& p : T(t).people_) if (p.alive && !p.player && !p.visitor) p.crown = static_cast<int8_t>(clampf(static_cast<float>(p.crown) + (side ? -by : by), -100, 100)); }

  // ---- roads. Nobody gets in or out of a town with an army sitting round it, except the army.
  void roads(int t, bool shut) { for (Road& q : r.roads_) if (q.a == t || q.b == t) { if (shut) q.closedUntil = std::max(q.closedUntil, today() + 2); else if (!H(q.a == t ? q.b : q.a).shut) q.closedUntil = std::min(q.closedUntil, today()); } }
  bool setOut(Host& h, int to) {
    const std::vector<int16_t> via = r.route(h.at, to, true); if (via.size() < 2) return false; float e = 0;
    for (size_t i = 1; i < via.size(); ++i) { float best = 1e9f; for (const Road& o : r.roads_) if ((o.a == via[i] && o.b == via[i - 1]) || (o.b == via[i] && o.a == via[i - 1])) best = std::min(best, o.effort); e += best; }
    h.to = static_cast<int16_t>(to); h.doing = March::Road; h.departT = r.now_; h.arriveT = r.now_ + static_cast<Minute>(e * 20) + 60; h.since = today(); return true;  // a cart with a cannon on it sets the pace
  }

  // ---- raising one, and sending it home
  void raise(int side) {
    int at = -1; float top = -1e9f; for (int t = 0; t < r.size(); ++t) { if (in(t) || T(t).founder_) continue; const float v = leans(t, side) + (walled(t) ? 8.0f : 0.0f) - (r.sites_[ix(t)].kind == SiteKind::City ? 40.0f : 0.0f) + d.range(0, 14); if (v > top) { top = v; at = t; } } if (at < 0) return;
    static const char* const him[] = {"Edric", "Perrin", "Aldous", "Wymond", "Corwin", "Joss"}; static const char* const her[] = {"Isolde", "Maude", "Rosamund", "Hawise", "Elowen", "Sabine"}; static const char* const of[] = {"Ashdown", "Thistlewood", "Fenwick", "Harcastle", "Marchbank", "Lorrimer", "Blackmere", "Underhay"};
    Host h; h.side = static_cast<int8_t>(side); h.her = d.chance(0.5f); h.captain = h.her ? her[d.below(6)] : him[d.below(6)]; h.captain += std::string(" ") + of[d.below(8)]; h.at = h.to = static_cast<int16_t>(at); h.men = 130 + s.arms[side] * 5; h.guns = static_cast<uint8_t>(1 + d.below(3)); h.cheer = d.range(60, 85); h.bread = d.range(12, 18); h.since = today(); h.regard = clampf(s.regard[side] * 0.4f, -40, 40);
    w.hosts.push_back(h); ++w.raised; say(at, house(side) + "'s army came over the hills to " + T(at).name() + ": " + num(h.men) + " of them, under Captain " + h.captain + "."); event(at, Ev::HostCame, None, None, static_cast<float>(side), 3); take(at, side, 0);
  }
  void scatter(int side, const std::string& why) {
    const Host* h = host(side); if (!h) return; const int t = h->at; if (H(t).by == side) { H(t).by = -1; H(t).shut = false; roads(t, false); } say(-1, why); w.clashes.erase(std::remove_if(w.clashes.begin(), w.clashes.end(), [&](const Clash& c) { return c.town == t && (c.side == side || !c.storm); }), w.clashes.end());
    w.hosts.erase(w.hosts.begin() + (h - w.hosts.data())); w.next[side] = today() + d.between(18, 32);
  }
  void disband() {
    for (int t = 0; t < r.size(); ++t) { if (H(t).shut) roads(t, false); const float dead = H(t).dead; H(t) = Hold{}; H(t).dead = dead; }
    if (!w.hosts.empty()) say(-1, "The armies are going home. It takes them a week, and they take the chickens.");
    w.hosts.clear(); w.clashes.clear();
    if (w.sworn >= 0 && r.player_ >= 0) { const bool won = w.sworn == s.heir; const float pay = won ? 40.0f + 30 * static_cast<float>(w.battles) + 60 * static_cast<float>(w.rank) : 10.0f; Town& c = T(r.player_); c.houseOf(c.P(c.player_)).coin += pay; say(-1, std::string("You are paid off, with ") + num(pay) + " coins" + (won ? " and a handshake from somebody with a great many buttons." : ", and nobody looks at you.")); }
    w.sworn = -1; w.rank = w.missed = 0;
  }

  // ---- gates
  void take(int t, int side, int how) {  // 0: opened. 1: gave in. 2: over the wall
    Hold& q = H(t); if (q.shut) roads(t, false); q.banner = static_cast<int8_t>(side); q.by = -1; q.shut = false; q.sway = 0; q.since = today(); ++w.taken; if (Host* h = in(t); h && h->side == side) { h->doing = March::Camp; h->since = today(); }
    event(t, Ev::TownTaken, None, None, static_cast<float>(side + how * 2), 3); for (Person& p : T(t).people_) if (T(t).resident(p)) p.joy = clampf(p.joy - (how == 2 ? 20.0f : how ? 8.0f : 3.0f), 0, 100);
  }
  void arrive(Host& h) {
    h.at = h.to; h.doing = March::Camp; h.since = today(); const int t = h.at, side = h.side; Hold& q = H(t);
    if (Host* e = other(t, side)) { if (!w.clash(t) || w.clash(t)->storm) { w.clashes.erase(std::remove_if(w.clashes.begin(), w.clashes.end(), [&](const Clash& c) { return c.town == t; }), w.clashes.end()); w.clashes.push_back({static_cast<int16_t>(t), false, h.side, tomorrow(), {}}); say(t, "Both armies are outside " + T(t).name() + ". Captain " + h.captain + " and Captain " + e->captain + " have been counting each other's fires all night. They will fight in the morning."); } return; }
    event(t, Ev::HostCame, None, None, static_cast<float>(side), 3); if (q.banner == side) return;
    if (!walled(t) || T(t).founder_) { take(t, side, 0); say(t, house(side) + "'s army walked into " + T(t).name() + ". There is no gate there to shut."); return; }
    q.by = static_cast<int8_t>(side); q.shut = false; q.since = today(); q.sway = 0; say(t, "Captain " + h.captain + " is outside " + T(t).name() + " with " + num(h.men) + " soldiers, asking very politely for the gate to be opened. They want an answer by noon tomorrow.");
  }
  Minute tomorrow() const { const Minute day = r.now_ - r.now_ % kDay; return day + kDay + kDawn; }
  void answer(int t) {
    Hold& q = H(t); Host* h = in(t); if (!h || h->side != q.by) { q.by = -1; return; }
    const float against = -leans(t, q.by); const float v = 0.06f + against * 0.014f + (r.sites_[ix(t)].kind == SiteKind::City ? 0.12f : 0.0f) + d.bell() * 0.25f - (h->men > pop(t) * 1.4f ? 0.15f : 0.0f) + q.sway;
    if (v <= 0) { say(t, T(t).name() + " opened its gate to " + house(q.by) + ". Nobody cheered, and nobody threw anything."); event(t, Ev::GateOpened, None, None, static_cast<float>(q.by), 3); take(t, q.by, 0); return; }
    q.shut = true; q.walls = r.sites_[ix(t)].kind == SiteKind::City ? 100.0f : 72.0f; q.nerve = clampf(62 + against * 0.3f, 35, 90); q.since = today(); h->doing = March::Siege; h->since = today(); ++w.sieges; roads(t, true); say(t, T(t).name() + " has shut its gate against " + house(q.by) + ", and the army has sat down outside it."); event(t, Ev::GatesShut, None, None, static_cast<float>(q.by), 3);
  }
  void lift(int t, const std::string& why) {
    Hold& q = H(t); const int side = q.by; if (side < 0) return; q.by = -1; if (q.shut) { q.shut = false; roads(t, false); ++w.lifted; } say(t, why); event(t, Ev::SiegeLifted, None, None, static_cast<float>(side), 3); for (Person& p : T(t).people_) if (T(t).resident(p)) p.joy = clampf(p.joy + 18, 0, 100);
    if (Host* h = in(t); h && h->side == side) { h->doing = March::Camp; h->cheer = std::max(12.0f, h->cheer - 10); if (!withdraw(*h)) scatter(side, house(side) + "'s army had nowhere left to go, and went home."); }
  }
  bool withdraw(Host& h) {  // somewhere friendly, and not where the other one is
    const Host* e = host(1 - h.side); int to = -1; float top = -1e9f; for (int t = 0; t < r.size(); ++t) { if (t == h.at || H(t).shut || (e && (e->at == t || (e->doing == March::Road && e->to == t)))) continue; const float v = (H(t).banner == h.side ? 60.0f : 0.0f) + leans(t, h.side) * 0.5f - static_cast<float>(std::max(0, far(h.at, t))) * 0.06f + d.range(0, 6); if (v > top) { top = v; to = t; } }
    return to >= 0 && setOut(h, to);
  }
  int far(int a, int b) const { const std::vector<int16_t> v = r.route(a, b, true); float e = 0; for (size_t i = 1; i < v.size(); ++i) for (const Road& o : r.roads_) if ((o.a == v[i] && o.b == v[i - 1]) || (o.b == v[i] && o.a == v[i - 1])) { e += o.effort; break; } return v.empty() ? 9999 : static_cast<int>(e * 12.5f); }

  // ---- a day in the life of an army
  float forage(int t, Host& h, bool inside) {  // what it takes for its supper. Inside a gate it can also reach the shops
    Town& c = T(t); const bool paid = h.gentle > today(); const float want = h.men * kEat; float got = 0;
    for (Business& b : c.businesses_) { if (b.civic || b.owner < 0 || (!inside && b.kind != BizKind::Farm && b.kind != BizKind::Pasture && b.kind != BizKind::Mill)) continue;
      for (Good g : {Good::Bread, Good::Flour, Good::Ale, Good::Meat, Good::Fish, Good::Vegetables, Good::Grain, Good::Livestock}) { float& q = b.stock[static_cast<int>(g)]; if (q < 8 || got >= want) continue; const float v = std::min(q * (paid ? 0.05f : 0.10f), want - got); q -= v; got += v; const float coin = v * c.price_[static_cast<int>(g)] * (paid ? 1.0f : 0.3f); b.coin += coin; } }
    if (!paid && inside) { sour(t, h.side, 0.25f); if (today() % 7 == 0) { const float v = std::min(c.treasury_ * 0.06f, 20 + 90 * c.scale_); c.treasury_ -= v; if (v > 5) event(t, Ev::Quartered, None, None, v, 1); } }
    return got / std::max(1.0f, want);
  }
  void day(Host& h) {
    const int side = h.side; h.bread -= 1; if (s.arms[side] > 8) h.bread += 0.55f; const float full = 130 + s.arms[side] * 5; if (h.men < full && h.doing != March::Siege) h.men = std::min(full, h.men + 5); const float up = h.hurt * 0.06f; h.hurt -= up; h.men += up * 0.6f;
    if (h.bread < 0) { h.bread = 0; h.cheer -= 4; h.men *= 0.985f; } else h.cheer += h.doing == March::Siege ? -0.7f : h.bread > 6 ? 0.7f : -0.5f;
    h.cheer = clampf(h.cheer, 0, 100); if (h.regard > 0) h.regard -= 0.1f; else h.regard += 0.1f;
    if (h.men < 70 || h.cheer < 6) { s.arms[side] = clampf(s.arms[side] - 10, 0, 100); return scatter(side, house(side) + "'s army has come apart. People are finding helmets in the hedges."); }
    if (h.doing == March::Road) return;
    const int t = h.at; if (w.clash(t) && !w.clash(t)->storm) return;
    if (h.doing == March::Siege) return besiege(h);
    if (H(t).by == side) return;  // waiting for an answer
    h.bread = std::min(24.0f, h.bread + forage(t, h, H(t).banner == side) * 1.3f);
    const int rested = today() - h.since; if (rested < 3 || h.cheer < 35 || !d.chance(0.2f + 0.05f * static_cast<float>(rested))) return;
    int to = -1; float top = -1e9f; const Host* e = host(1 - side);
    for (int k = 0; k < r.size(); ++k) { if (k == t) continue; const int m = far(t, k); if (m > 9000) continue; const bool foe = e && e->doing != March::Road && e->at == k; if (foe && strength(h) < strength(*e) * 1.05f) continue; if (H(k).banner == side && !foe) continue;
      const float v = (r.sites_[ix(k)].kind == SiteKind::City ? 34.0f : walled(k) ? 24.0f : 7.0f) + (foe ? 16.0f : 0.0f) + (H(k).shut ? 14.0f : 0.0f) + (h.bread < 8 && r.sites_[ix(k)].living == Living::Farming ? 14.0f : 0.0f) - static_cast<float>(m) * 0.05f + d.range(0, 16); if (v > top) { top = v; to = k; } }
    if (to >= 0 && setOut(h, to)) say(t, house(side) + "'s army left " + T(t).name() + ", on the road to " + T(to).name() + ".");
  }
  void besiege(Host& h) {
    const int t = h.at; Hold& q = H(t); if (!q.shut || q.by != h.side) { h.doing = March::Camp; return; } Town& c = T(t); roads(t, true); h.bread = std::min(24.0f, h.bread + forage(t, h, false) * 0.5f); const int days = today() - q.since;
    q.walls = clampf(q.walls - static_cast<float>(h.guns) * 1.1f - h.men * 0.0022f, 0, 100); q.nerve = clampf(q.nerve - (c.stats().avgFood < 45 ? 3.4f : days > 12 ? 1.6f : 0.9f), 0, 100);
    for (Person& p : c.people_) if (c.resident(p)) p.joy = clampf(p.joy - 0.8f, 0, 100);
    if (d.chance(0.10f)) { const float fell = d.range(4, 14); h.men -= fell; q.dead += fell * 0.4f; h.cheer -= 3; q.nerve = clampf(q.nerve + 5, 0, 100); say(t, "In the dark before morning some people from " + c.name() + " went out through a cellar, set fire to " + std::string(d.chance(0.5f) ? "the army's hay" : "two supply carts") + ", and were home for breakfast."); h.bread = std::max(0.0f, h.bread - 1.5f); }
    else if (h.guns && d.chance(0.16f)) { const Id at = home(t); if (at >= 0 && d.chance(0.35f)) { c.ignite(at, None); say(t, "A firebomb came over the wall of " + c.name() + " and landed on a roof."); } else say(t, d.chance(0.25f) ? "One of the cannon outside " + c.name() + " burst. It did the wall no harm at all." : "The cannon outside " + c.name() + " went on until dark. A piece of the wall came down that had been there four hundred years."); }
    if (w.clash(t)) return;
    if (q.nerve < 16) { say(t, c.name() + " could not go on, and opened its gate on terms. The soldiers walked in quietly. Some of them gave their bread away."); take(t, h.side, 1); return; }
    if (h.bread < 0.5f || h.cheer < 16) { lift(t, "The army outside " + c.name() + " ran out of " + (h.bread < 0.5f ? "bread" : "patience") + ". In the morning there was only mud, and a great many holes."); return; }
    if (days > 5 && (q.walls < 45 || days > 20) && h.cheer > 24 && d.chance(0.3f)) { w.clashes.push_back({static_cast<int16_t>(t), true, h.side, tomorrow(), {}}); say(t, "They are tying ladders together outside " + c.name() + ". They will come over the wall in the morning."); }
  }

  // ---- battles
  void darken(float by) { r.magic_->mana = clampf(r.magic_->mana - by, -99, 99); }
  Id home(int t) { Town& c = T(t); const std::vector<Id>& l = c.byKind_[static_cast<size_t>(PlaceKind::House)]; for (int i = 0; i < 12 && !l.empty(); ++i) { const Id h = l[ix(d.below(static_cast<int>(l.size())))]; if (c.L(h).usable() && !c.L(h).yours) return h; } return None; }
  int cutDown(int t, int side, int most) {  // people of the town
    Town& c = T(t); int n = 0; for (int tries = 0; tries < most * 20 && n < most && !c.people_.empty(); ++tries) { const Id i = d.below(static_cast<int>(c.people_.size())); Person& p = c.P(i); const int a = c.age(p); if (!c.resident(p) || a < 17 || a > 64 || p.pregnantUntil > 0 || d.unit() * 1.4f > 0.9f + p.trait[Courage] * 0.5f) continue; const int32_t e = event(t, Ev::CutDown, None, i, static_cast<float>(side), 3); c.noteLife(i, e); if (p.household >= 0) for (Id m : c.houseOf(p).members) if (m != i && c.P(m).alive && c.P(m).inTown) c.learn(c.P(m), e, None, None, 0, 1); c.die(p); ++n; }
    w.folk += n; return n;
  }
  float odds(const Clash& c) const {  // for whoever came to fight
    const Host* a = w.host(c.side); if (!a) return 0; float A = strength(*a) * (1 + c.edge[c.side]), D;
    if (c.storm) { const Hold q = w.hold(c.town); const TownStats p = r.town(c.town).stats(); D = (static_cast<float>(p.population - p.children) * 0.28f + q.walls * 1.3f + q.nerve * 0.7f) * (1 + c.edge[1 - c.side]); } else { const Host* b = w.host(1 - c.side); D = (b ? strength(*b) : 1.0f) * 1.08f * (1 + c.edge[1 - c.side]); }
    const float x = A / std::max(1.0f, D); return clampf(x * x / (1 + x * x), 0.04f, 0.96f);
  }
  void wound(Host& h, float share) { const float fell = h.men * share; h.men -= fell; h.hurt += fell * 0.5f; w.last.dead += static_cast<int32_t>(fell * 0.4f); H(h.at).dead += fell * 0.4f; }
  void resolve(const Clash k, int decided) {  // decided: who won a fight between two champions, or -1
    const int t = k.town, a = k.side, b = 1 - a; Host *A = host(a), *B = k.storm ? nullptr : host(b); if (!A || (!k.storm && !B)) return; Town& c = T(t); const bool won = decided >= 0 ? decided == a : d.chance(odds(k)); w.last = {today(), static_cast<int16_t>(t), static_cast<int8_t>(won ? a : b), 0, 0, k.storm}; ++w.fought;
    if (k.storm) {
      ++w.stormed; if (decided < 0) { const float hard = d.range(0.12f, 0.24f); wound(*A, won ? hard : hard * 1.4f); w.last.folk = cutDown(t, b, static_cast<int>(1 + pop(t) * d.range(0.003f, won ? 0.014f : 0.007f))); H(t).dead += static_cast<float>(w.last.folk) * 0.5f; darken(2); }
      if (won) {
        say(t, decided >= 0 ? T(t).name() + "'s champion lost, and the gate was opened, as they had sworn." : house(a) + "'s army came over the wall of " + c.name() + ". " + losses()); take(t, a, decided >= 0 ? 1 : 2);
        if (decided < 0) { for (int i = d.between(1, 3); i > 0; --i) if (const Id at = home(t); at >= 0) c.ignite(at, None); float loot = c.treasury_ * 0.3f; c.treasury_ -= loot; for (Business& q : c.businesses_) if (!q.civic && q.coin > 20 && d.chance(0.5f)) { const float v = q.coin * 0.3f; q.coin -= v; loot += v; } sour(t, a, 9); say(t, "The soldiers were let loose in " + c.name() + " until dark. They carried off " + num(loot) + " coins, and things nobody has put a price on."); A->cheer = clampf(A->cheer + 12, 0, 100); s.arms[a] = clampf(s.arms[a] - 3, 0, 100); }
      } else { H(t).nerve = clampf(H(t).nerve + 22, 0, 100); A->cheer = clampf(A->cheer - 24, 0, 100); s.arms[a] = clampf(s.arms[a] - d.range(5, 11), 0, 100); event(t, Ev::Defended, None, None, static_cast<float>(a), 3); say(t, c.name() + (decided >= 0 ? "'s champion won, and the army has to go." : " threw them back off the wall. " + losses())); r.soldiersFall(a); if (decided >= 0 || d.chance(0.45f)) lift(t, "The army packed up and left " + c.name() + " alone."); }
    } else {
      const int side = won ? a : b; Host &W = won ? *A : *B, &L = won ? *B : *A; if (decided < 0) { wound(L, d.range(0.24f, 0.42f)); wound(W, d.range(0.09f, 0.2f)); darken(5 * (1 + r.magic_->mana * 0.01f)); if (d.chance(0.4f)) if (const Id at = home(t); at >= 0) c.ignite(at, None); }
      W.cheer = clampf(W.cheer + 14, 0, 100); L.cheer = clampf(L.cheer - (decided >= 0 ? 12.0f : 26.0f), 0, 100); s.arms[1 - side] = clampf(s.arms[1 - side] - d.range(5, 11), 0, 100); s.arms[side] = clampf(s.arms[side] - d.range(2, 6), 0, 100); ++s.battles[side]; event(t, Ev::Battled, None, None, static_cast<float>(side), 3);
      say(t, decided >= 0 ? house(1 - side) + "'s champion went down in front of both armies outside " + c.name() + ", and they marched away as they had sworn to." : house(side) + " beat " + house(1 - side) + " in the fields outside " + c.name() + ". " + losses()); if (decided < 0) r.soldiersFall(1 - side); else r.chronicle("The quarrel at " + c.name() + " was settled by two people with swords, and everybody else went home alive");
      Hold& q = H(t); if (q.by == 1 - side) { q.by = -1; if (q.shut) { q.shut = false; roads(t, false); ++w.lifted; event(t, Ev::SiegeLifted, None, None, static_cast<float>(1 - side), 3); } }
      const int lost = 1 - side; if (L.men < 90 || L.cheer < 12 || !withdraw(L)) scatter(lost, "What was left of " + house(lost) + "'s army went home in threes and fours."); Host* h = host(side); if (h) { h->since = today(); h->doing = March::Camp; if (q.banner != side && q.by != side) take(t, side, 0); else if (q.shut) h->doing = March::Siege; }
    }
    if (decided < 0 && H(t).dead > 8 && d.chance(0.6f)) { H(t).dead *= 0.5f; say(t, "Afterwards both sides put down their weapons outside " + c.name() + " and buried people together until it was too dark to see whose they were."); }
    if (w.sworn >= 0 && r.player_ == t && !r.outside_ && w.part < 0 && (w.sworn == a || (!k.storm && w.sworn == b))) { ++w.missed; if (Host* h = host(w.sworn)) h->regard = clampf(h->regard - 30, -100, 100); if (w.missed > 1) { s.regard[w.sworn] = clampf(s.regard[w.sworn] - 30, -100, 100); w.sworn = -1; w.rank = w.missed = 0; } }
  }
  std::string losses() const { const int n = w.last.dead, f = w.last.folk; return std::to_string(n) + " soldiers were killed" + (f ? ", and " + std::to_string(f) + (f == 1 ? " person" : " people") + " who lived there" : "") + "."; }

  void hourly(int hour) {
    for (size_t i = 0; i < w.hosts.size(); ++i) if (w.hosts[i].doing == March::Road && r.now_ >= w.hosts[i].arriveT) arrive(w.hosts[i]);
    if (hour == 10) { std::vector<Clash> now; for (const Clash& c : w.clashes) if (c.at <= r.now_) now.push_back(c); w.clashes.erase(std::remove_if(w.clashes.begin(), w.clashes.end(), [&](const Clash& c) { return c.at <= r.now_; }), w.clashes.end()); for (const Clash& c : now) resolve(c, -1); }
    if (hour != 12) return;
    if (s.reign != Reign::War) { if (!w.hosts.empty() || w.sworn >= 0) disband(); } else {
      if (!w.next[0] && !w.next[1]) { const int first = d.below(2); w.next[first] = today() + d.between(3, 7); w.next[1 - first] = w.next[first] + d.between(5, 14); }
      for (int k = 0; k < 2; ++k) if (!host(k) && today() >= w.next[k] && s.arms[k] > 14) raise(k);
      for (int t = 0; t < r.size(); ++t) if (H(t).by >= 0 && !H(t).shut && today() > H(t).since) answer(t);
      for (int k = 0; k < 2; ++k) if (Host* h = host(k)) day(*h);
      if (w.sworn >= 0) { const Host* h = host(w.sworn); if (h && h->doing != March::Road && h->at == r.player_) { Town& c = T(r.player_); c.houseOf(c.P(c.player_)).coin += 4 + 3 * static_cast<float>(w.rank); } } }
    for (int t = 0; t < r.size(); ++t) { Hold& q = H(t); if (q.shut) roads(t, true); if (q.dead <= 0) continue; q.dead = std::max(0.0f, q.dead - (q.shut ? 0.6f : 1.5f + pop(t) * 0.006f)); if (q.dead > 6 && r.magic_->mana < 5 && d.chance(0.06f)) { q.dead -= 4; r.riseNear(t); say(t, "Not all the dead outside " + T(t).name() + " were buried in time. Something was seen walking there, in the shape of a soldier."); } }
  }

  // ---- one person in the middle of it
  Town& here() { return T(r.player_); }
  Person& me() { Town& c = here(); return c.P(c.player_); }
  Host* near() { return in(r.player_); }
  Hold& gate() { return H(r.player_); }
  bool governs() { const Powers& p = *r.powers_; Town& c = here(); return c.founder_ || c.mayor_ == c.player_ || (p.mine >= 0 && p.rank == Leader && p.rules(p.mine, r.player_)); }
  int partOf(const Clash& c) const { const Hold q = w.hold(c.town); return c.storm ? (w.sworn == c.side ? c.side : 1 - c.side) : w.sworn < 0 && q.shut ? 1 - q.by : w.sworn; }  // whose side they would be on, or -1. In a storm everybody is on the wall, and a town that has been shut in goes out to meet whoever comes to help
  int slipTo() { const int t = r.player_; if (gate().shut) { int to = -1, top = 99999; for (const Road& q : r.roads_) if (q.a == t || q.b == t) { const int o = q.a == t ? q.b : q.a; const int m = static_cast<int>(q.effort * 12.5f); if (!H(o).shut && m < top) { top = m; to = o; } } return to; } for (const Road& q : r.roads_) if (q.a == t || q.b == t) { const int o = q.a == t ? q.b : q.a; if (H(o).shut) return o; } return -1; }
  void seen(Ev k, float amount, int weight) { event(r.player_, k, here().player_, None, amount, weight); }
  // What a battle leaves behind in whoever stood in it. Wall: whether theirs was the side on the wall
  std::string after(WarDeed k, int side, bool won, bool wall, int got, const std::string& cut) {
    static const char* const line[] = {"You remember the noise, and then how quiet it was.", "There was somebody your own age on the other end of it. Neither of you seemed to know what to do next, and then it was over.", "For a long time there is only the back of the person in front of you, and then there isn't.", "You lose a boot in the mud, and never find it."}; static const char* const bow[] = {"You shoot until your fingers bleed. You never see where any of them land.", "From back there it looks like weather.", "You run out of arrows and go looking for more, which is worse."}; static const char* const carry[] = {"You carry eleven people out of it. Nine of them ask you the same question.", "They don't shoot at you, mostly. You stop hearing it after a while.", "One of them makes a joke on the way back. You will remember the joke."};
    std::string x = k == WarDeed::Line ? line[d.below(4)] : k == WarDeed::Bow ? bow[d.below(3)] : carry[d.below(3)]; x += k == WarDeed::Stretcher ? "" : won ? wall ? " The wall holds." : " You have won, they tell you." : wall ? " The wall doesn't hold." : " You have lost, and are walking away from it, with everybody else who can.";
    x += " " + losses() + cut; return x + paid(k, side, won, got);
  }
  std::string paid(WarDeed k, int side, bool won, int got) {  // what it changes between them and everybody else
    std::string x; const int t = r.player_; if (got > 0) carried(t, got);
    if (k != WarDeed::Stretcher) { if (Host* h = host(side); h && w.sworn == side) h->regard = clampf(h->regard + (k == WarDeed::Line ? 16.0f : 9.0f), -100, 100); if (w.sworn == side) { s.regard[side] = clampf(s.regard[side] + 8, -100, 100); w.missed = 0; const uint8_t up = w.battles >= 5 ? 2 : w.battles >= 2 ? 1 : 0; if (up > w.rank) { w.rank = up; x = std::string(" Afterwards they make you a ") + warRank(up) + ", mostly because of who is left."; } } else if (won) seen(Ev::StoodFast, 0, 2); }
    Person& p = me(); p.joy = clampf(p.joy - 12, 0, 100); p.rest = clampf(p.rest - 30, 0, 100); return x;
  }
  void carried(int t, int got) { w.saved += got; for (Host& h : w.hosts) if (h.at == t || h.to == t) { h.regard = clampf(h.regard + 14, -100, 100); h.hurt = std::max(0.0f, h.hurt - static_cast<float>(got)); h.men += static_cast<float>(got) * 0.5f; } Hold& q = H(t); q.dead = std::max(0.0f, q.dead - static_cast<float>(got) * 0.5f); seen(Ev::CarriedOut, static_cast<float>(got), 2); }
};

void Region::raiseWar(uint64_t seed) { war_ = std::make_unique<Campaign>(); war_->dice = mix64(seed ^ 0x57415221ULL); war_->holds.resize(towns_.size()); for (auto& t : towns_) t->war_ = war_.get(); }
void Region::campaigning(int hour) { Marshal(*this).hourly(hour); }

Vec2 Region::where(const Host& h, double t) const {
  const Site& a = sites_[ix(h.at)]; const Vec2 here{static_cast<float>(a.x) + 0.5f, static_cast<float>(a.y) + 0.5f}; if (h.doing != March::Road) return here;
  Journey j; j.via = route(h.at, h.to, true); j.departT = h.departT; j.arriveT = h.arriveT; const Vec2 v = where(j, t); return v.x > 0 ? v : here;
}
float Region::battleOdds(int t) const { const Clash* c = war_->clash(t); return c ? Marshal(const_cast<Region&>(*this)).odds(*c) : 0; }

std::string Region::hostText(int side) const {
  const Host* h = war_->host(side); if (!h) return std::string(causeName(side)) + " has no army in the Vale."; const int32_t day = static_cast<int32_t>(now_ / kDay); const std::string at = town(h->at).name();
  std::string t = "Captain " + h->captain + " has " + num(h->men) + " soldiers" + (h->guns ? " and " + std::to_string(h->guns) + " cannon" : "") + (h->doing == March::Road ? " on the road to " + town(h->to).name() : h->doing == March::Siege ? " around " + at : war_->hold(h->at).banner == side ? " in " + at : " outside " + at) + ". ";
  t += h->cheer > 70 ? "They sing at night." : h->cheer > 45 ? "They grumble, which is how you know they are all right." : h->cheer > 22 ? "It has gone quiet round their fires." : "People leave every night, and nobody goes after them.";
  t += h->bread > 9 ? " They are well fed." : h->bread > 3 ? " They have bread for about " + num(h->bread) + " days." : " They are hungry."; if (h->gentle > day) t += " The captain is paying for what they take."; return t;
}
std::string Region::warText(int t) const {
  if (t < 0 || t >= size()) return "";
  const Hold q = war_->hold(t); const int32_t day = static_cast<int32_t>(now_ / kDay); const std::string n = town(t).name(); std::string s; if (strife_->reign != Reign::War && q.banner < 0 && q.dead < 1) return "";
  if (const Clash* c = war_->clash(t)) s = (c->storm ? std::string(causeName(c->side)) + "'s army means to come over the wall" : std::string("The two armies will fight outside ") + n) + (c->at / kDay == now_ / kDay ? " today at ten. " : " tomorrow at ten. ");
  if (q.shut) s += n + " has shut its gate against " + causeName(q.by) + (day > q.since ? ", and has held out for " + std::to_string(day - q.since) + (day - q.since > 1 ? " days. " : " day. ") : ". ") + (q.walls > 65 ? "The wall is sound" : q.walls > 35 ? "The wall is cracked" : "There is more gap than wall") + (q.nerve > 60 ? ", and nobody is talking about giving in." : q.nerve > 32 ? ", and people have begun to count the flour." : ", and somebody has started to sew a white flag.");
  else if (q.by >= 0) s += std::string(causeName(q.by)) + "'s army is at the gate, and wants an answer by noon" + (day > q.since ? "." : " tomorrow.");
  else if (q.banner >= 0) s += std::string(causeName(q.banner)) + "'s flag is flying over " + n + ".";
  if (q.dead >= 1) s += std::string(s.empty() || s.back() == ' ' ? "" : " ") + "There are " + (q.dead < 6 ? "still a few people" : num(q.dead) + " people") + " to bury.";
  return s;
}

const char* warDeedName(WarDeed k) {
  static const char* const n[] = {"Enlist with them", "Leave the army", "Stand in the front line", "Shoot from behind it", "Carry the wounded", "Offer to settle it, one against one", "Speak for opening the gate", "Speak for shutting the gate", "Work on the wall", "Bring food in through the lines", "Slip past the army at night", "Open the gate in the night", "Sell the army food", "Ask the captain to spare the town", "Tend their wounded", "Bury the dead", "Carry terms between the captains"};
  return n[clampi(static_cast<int>(k), 0, kWarDeeds - 1)];
}
std::vector<WarDeed> Region::warDeeds() const {
  std::vector<WarDeed> out; if (player_ < 0 || (outside_ && !byArmy()) || depths_->inside >= 0) return out; Marshal g(const_cast<Region&>(*this)); const Host* h = g.near(); const Hold& q = g.gate(); const Clash* c = war_->clash(player_); const bool field = outside_, inside = h && (field || !q.shut);
  const auto add = [&](WarDeed k, bool on) { if (on) out.push_back(k); };
  add(WarDeed::Line, c != nullptr); add(WarDeed::Bow, c != nullptr); add(WarDeed::Stretcher, c != nullptr); add(WarDeed::Champion, c != nullptr);
  add(WarDeed::LetIn, !field && q.by >= 0 && !q.shut); add(WarDeed::KeepOut, !field && q.by >= 0 && !q.shut); add(WarDeed::Walls, !field && q.shut); add(WarDeed::Smuggle, !field && q.shut); add(WarDeed::OpenGate, !field && q.shut); add(WarDeed::Slip, !field && g.slipTo() >= 0);
  add(WarDeed::Enlist, inside && war_->sworn < 0); add(WarDeed::Supply, inside); add(WarDeed::Plead, inside && q.banner == h->side); add(WarDeed::Heal, inside && h->hurt > 2); add(WarDeed::Bury, q.dead >= 1); add(WarDeed::Terms, inside && war_->hosts.size() > 1); add(WarDeed::Leave, war_->sworn >= 0); return out;
}
std::string Region::warRefusal(WarDeed k) const {
  if (player_ < 0) return "You aren't anywhere.";
  if ((outside_ && !byArmy()) || depths_->inside >= 0) return "Not from out here.";
  if (wilds_->facing >= 0) return facingText();
  const std::vector<WarDeed> can = warDeeds(); if (std::find(can.begin(), can.end(), k) == can.end()) return "There is no call for that here."; Marshal g(const_cast<Region&>(*this)); const Person& p = g.me(); const Host* h = g.near(); const Clash* c = war_->clash(player_); const int32_t day = g.today(); const int hour = static_cast<int>(now_ % kDay) / 60; const Hold& q = g.gate();
  if (p.jailUntilDay > day) return "You are locked up.";
  if (war_->done[static_cast<int>(k)] == day + 1 && k != WarDeed::Enlist && k != WarDeed::Leave) return "You have done what you can of that today.";
  const bool dark = hour >= 20 || hour < 4;
  switch (k) {
    case WarDeed::Enlist: return h->regard < -25 ? "Captain " + h->captain + " remembers you, and not fondly." : g.here().age(p) < 16 ? "They send you home to your mother." : p.injury > 0.5f ? "They look at how you are standing, and say no." : "";
    case WarDeed::Line: case WarDeed::Bow: if (war_->part >= 0) return kPromised; if (g.partOf(*c) < 0) return "This is between soldiers. Enlist first."; if (p.injury > 0.5f) return "You can hardly stand."; [[fallthrough]];
    case WarDeed::Stretcher: if (war_->part >= 0) return kPromised; return c->at - now_ > hm(5) ? "It won't begin before ten in the morning. Come back then." : "";
    case WarDeed::Champion: { if (g.partOf(*c) < 0) return "Nobody has asked you to speak for them. Enlist first."; if (p.injury > 0.3f) return "Not in this state."; if (c->at - now_ > hm(14)) return "They will listen in the morning, when they can see what it will cost."; const float e = g.odds(*c); return e < 0.2f || e > 0.8f ? "One side is sure of winning, and laughs at the idea." : ""; }
    case WarDeed::LetIn: case WarDeed::KeepOut: return hour < 7 || hour > 21 ? "Everybody is in bed, or pretending to be." : g.here().outcast() ? "Nobody here will listen to you." : "";
    case WarDeed::Walls: return q.walls > 97 ? "There is nothing left to mend." : hour < 6 || hour > 18 ? "Not in the dark." : p.injury > 0.5f ? "You can't lift anything like this." : "";
    case WarDeed::Smuggle: if (g.here().houseOf(p).coin < 30) return "You would need thirty coins to buy it with."; [[fallthrough]];
    case WarDeed::Slip: return !dark ? "They would see you. Wait until dark." : p.injury > 0.6f ? "You are too badly hurt to run." : "";
    case WarDeed::OpenGate: return !dark ? "Not with the whole town looking at you. Wait until dark." : war_->sworn >= 0 && war_->sworn != q.by ? "You have sworn to keep them out." : "";
    case WarDeed::Supply: { float n = 0; const Household& u = g.here().houseOf(p); for (Good x : {Good::Bread, Good::Flour, Good::Meat, Good::Fish, Good::Ale, Good::Vegetables}) n += u.pantry[static_cast<int>(x)]; return n < 8 ? "You haven't enough food to be worth selling." : ""; }
    case WarDeed::Plead: return h->gentle > day ? "The captain has given their word already." : "";
    case WarDeed::Terms: { const Host* o = war_->host(1 - h->side); return war_->sworn >= 0 ? "You have taken a side. Nobody would believe you." : !o || o->doing == March::Road ? "The other army is on the move. Nobody can say where you would find it." : h->regard < 15 ? "Captain " + h->captain + " doesn't know you well enough to trust you with this. Be of use to them first." : day - war_->done[static_cast<int>(k)] < 6 && war_->done[static_cast<int>(k)] ? "They need some days to get over the last time." : far_(player_, o->at) > 900 ? "The other army is more than a day away." : ""; }
    default: return "";
  }
}
int Region::far_(int a, int b) const { return Marshal(const_cast<Region&>(*this)).far(a, b); }

DeedResult Region::warDeed(WarDeed k) {
  sync(); if (k >= WarDeed::Count) return {false, ""}; { const std::string no = warRefusal(k); if (!no.empty()) return {false, no}; }
  const int t = player_; const size_t n = static_cast<size_t>(k); const int32_t day = static_cast<int32_t>(now_ / kDay); war_->done[n] = day + 1; const float fight = armed() + wilds_->craft * 0.008f + beside(false) * 0.3f;
  const auto standing = [&](float by) { Marshal g(*this); Town& c = g.here(); const Id sq = c.P(c.player_).act.place; if (sq >= 0) for (Id i : std::vector<Id>(c.L(sq).occupants)) if (i != c.player_ && c.awakeHere(c.P(i), sq)) { Rel& q = c.rel(i, c.player_); q.respect = clampf(q.respect + by, -100, 100); q.affection = clampf(q.affection + by * 0.6f, -100, 100); } };
  const auto stillHere = [&] { return player_ == t && at(t).P(at(t).player_).alive && at(t).P(at(t).player_).jailUntilDay <= at(t).today(); };
  switch (k) {
    case WarDeed::Enlist: { advance(30); Marshal g(*this); Host* h = g.near(); if (!h || !stillHere()) return {false, "They are packing up. Too late."}; war_->sworn = h->side; war_->rank = 0; war_->battles = war_->missed = 0; g.here().houseOf(g.me()).coin += 30; g.seen(Ev::Enlisted, h->side, 2); strife_->regard[h->side] = clampf(strife_->regard[h->side] + 8, -100, 100); h->regard = clampf(h->regard + 6, -100, 100); return {true, "You make your mark, and they give you thirty coins, a coat somebody else has worn, and a place by a fire. Be there when they fight. Nobody minds where you sleep."}; }
    case WarDeed::Leave: { Marshal g(*this); const int s = war_->sworn; Host* h = g.host(s); const bool ran = war_->clash(t) != nullptr; if (h) h->regard = clampf(h->regard - (ran ? 60.0f : 12.0f), -100, 100); strife_->regard[s] = clampf(strife_->regard[s] - (ran ? 35.0f : 8.0f), -100, 100); war_->sworn = -1; war_->rank = 0; return {true, ran ? "You leave the coat folded on your blanket and go, the night before. They will all know in the morning." : "You hand back the coat. \"Somebody has to go home,\" says the sergeant, and shakes your hand."}; }
    case WarDeed::Line: case WarDeed::Bow: case WarDeed::Stretcher: {
      int side; { Marshal g(*this); Clash* c = nullptr; for (Clash& x : war_->clashes) if (x.town == t) c = &x; side = g.partOf(*c); war_->part = static_cast<int8_t>(k); war_->partSide = static_cast<int8_t>(side); if (k != WarDeed::Stretcher) c->edge[side] += (k == WarDeed::Line ? 0.05f : 0.03f) + fight * 0.05f + 0.02f * static_cast<float>(war_->rank); }
      const Clash c0 = *war_->clash(t); const int fought = war_->fought; advance(static_cast<int>(std::max<Minute>(1, c0.at - now_))); war_->part = -1; war_->partSide = -1; if (war_->fought == fought || !stillHere()) return {true, "You wait all morning with your heart in your mouth, and nothing happens. Nobody knows why."};
      advance(90); Marshal g(*this); const bool won = war_->last.won == side; ++war_->battles; const bool hurt = k != WarDeed::Stretcher ? g.d.chance(clampf((k == WarDeed::Line ? 0.55f : 0.24f) - fight * 0.12f + (won ? 0.0f : 0.15f), 0.05f, 0.85f)) : g.d.chance(0.08f); const float cut = g.d.range(0.12f, won ? 0.4f : 0.6f);
      std::string cutText; if (hurt) { harm(t, g.here().player_, turned(cut)); cutText = cut > 0.35f ? " You are badly hurt." : " Some of the blood is yours."; }
      return {true, g.after(k, side, won, c0.storm && side != c0.side, k == WarDeed::Stretcher ? 3 + g.d.below(6) + static_cast<int>(magic_->known[static_cast<size_t>(School::Mend)] * 0.08f) : 0, cutText)}; }
    case WarDeed::Champion: {
      Marshal g(*this); Clash c = *war_->clash(t); const int side = g.partOf(c); const float odds = clampf(0.34f + fight * 0.22f + static_cast<float>(war_->rank) * 0.05f - g.me().injury * 0.5f, 0.06f, 0.88f); const bool won = g.d.chance(odds); const float cut = won ? g.d.range(0, 0.25f) : g.d.range(0.35f, 0.7f); war_->clashes.erase(std::remove_if(war_->clashes.begin(), war_->clashes.end(), [&](const Clash& x) { return x.town == t; }), war_->clashes.end());
      war_->part = static_cast<int8_t>(k); g.resolve(c, won ? side : 1 - side); war_->part = -1; ++war_->battles; harm(t, g.here().player_, turned(cut)); g.seen(Ev::Championed, won ? 1.0f : 0.0f, 3); if (war_->sworn >= 0) strife_->regard[war_->sworn] = clampf(strife_->regard[war_->sworn] + (won ? 25.0f : 5.0f), -100, 100); magic_->mana = clampf(magic_->mana + 1, -99, 99);
      return {true, std::string("Both captains say yes faster than you expected. They clear a space, and a very large person comes out into it. ") + (won ? "It takes a long time, and then it is over, and you are the one still standing. Nobody cheers at first. Then everybody does, on both sides. They are all going to live." : "You do better than anybody thought you would, and it isn't enough. They let you get up. Your side goes away, as it swore to. Nobody else is dead, and somebody brings you water to say so.")}; }
    case WarDeed::LetIn: case WarDeed::KeepOut: {
      { Town& c = at(t); const Id sq = c.findPlace(PlaceKind::Square, None); if (!c.placed_) { const DeedResult go = c.goTo(sq); if (!go.ok) return go; } else if (!c.placePlayer(sq)) return {false, "You can't get to the square."}; } advance(40); Marshal g(*this); Hold& q = g.gate(); if (q.by < 0 || q.shut) return {false, "It has been decided already."}; const bool rule = g.governs(); const float to = k == WarDeed::KeepOut ? 1.0f : -1.0f; const size_t ears = g.here().L(g.me().act.place).occupants.size(); q.sway = rule ? to * 9 : clampf(q.sway + to * (0.1f + std::min(0.2f, static_cast<float>(ears) * 0.012f)), -0.4f, 0.4f); if (Host* h = g.near()) h->regard = clampf(h->regard - to * 10, -100, 100);
      return {true, rule ? (to > 0 ? "It is yours to say, and you say it. They drop the bar across the gate behind you, and everybody looks at it, and then at you." : "It is yours to say. You tell them to open it at noon, and to hide the good cheese.") : to > 0 ? "\"They will ask politely once,\" you tell them. People look at the wall as if they had never noticed it was there." : "You ask them who they think will be standing on that wall. Nobody answers. Some of them look at their children."}; }
    case WarDeed::Walls: { advance(240); Marshal g(*this); if (!stillHere()) return {false, "You have to stop."}; Hold& q = g.gate(); if (!q.shut) return {true, "You are still carrying stones when somebody tells you it's over."}; q.walls = clampf(q.walls + 6, 0, 100); q.nerve = clampf(q.nerve + 2, 0, 100); Person& me = g.me(); me.rest = clampf(me.rest - 18, 0, 100); me.food = clampf(me.food - 10, 0, 100); g.seen(Ev::StoodFast, 1, 1); standing(3); return {true, "Four hours of carrying stones up a ladder. Somebody's grandmother is beside you, mixing mortar in a soup pot. The gap is a little smaller than it was."}; }
    case WarDeed::Smuggle: { { Marshal g(*this); g.here().houseOf(g.me()).coin -= 30; } advance(300); Marshal g(*this); if (!stillHere()) return {false, "You don't get far."}; Town& c = g.here(); Hold& q = g.gate(); const float odds = clampf(0.6f + wilds_->craft * 0.003f + (guilds_->rank[0] ? 0.12f : 0.0f) + magic_->known[static_cast<size_t>(School::Glamour)] * 0.002f, 0.1f, 0.94f);
      if (!g.d.chance(odds)) { harm(t, c.player_, turned(g.d.range(0.1f, 0.35f))); if (Host* h = g.near()) { h->regard = clampf(h->regard - 15, -100, 100); h->bread += 0.3f; } return {true, "A dog barks, and then a great many people do. You get back in through the drain without the sacks, and not in one piece. The army has your flour."}; }
      float left = 60; for (Business& b : c.businesses_) if (left > 0 && b.open && (b.kind == BizKind::Bakery || b.kind == BizKind::Store)) { b.stock[static_cast<int>(Good::Bread)] += 30; left -= 30; } q.nerve = clampf(q.nerve + 9, 0, 100); g.seen(Ev::Smuggled, 0, 2); standing(6); return {true, "Out through the drain with an empty sack, and back before light with a full one, and eleven other people doing the same behind you. In the morning there is bread in the window. Nobody asks. Everybody knows."}; }
    case WarDeed::Slip: { int to; bool ok; { Marshal g(*this); to = g.slipTo(); ok = g.d.chance(clampf(0.68f + wilds_->craft * 0.003f + magic_->known[static_cast<size_t>(School::Glamour)] * 0.002f, 0.1f, 0.95f)); } if (!ok) { advance(120); Marshal g(*this); harm(t, g.here().player_, turned(g.d.range(0.08f, 0.3f))); return {true, "You get as far as the second ditch. Somebody shouts, and you run back with arrows going past you, which sound like birds."}; }
      int mins = 600; for (const Road& q : roads_) if ((q.a == t && q.b == to) || (q.b == t && q.a == to)) mins = static_cast<int>(q.effort * 15) + 60; leaveTown(); advance(mins); enterTown(to); return {true, "You lie in the wet grass for an hour, listening to them snore, and then you go between two fires on your hands and knees. By morning you are in " + town(to).name() + "."}; }
    case WarDeed::OpenGate: { advance(60); Marshal g(*this); if (!stillHere() || !g.gate().shut) return {false, "The moment has gone."}; Town& c = g.here(); const int side = g.gate().by; const bool seen = g.d.chance(clampf(0.5f - wilds_->craft * 0.002f - magic_->known[static_cast<size_t>(School::Glamour)] * 0.002f, 0.08f, 0.6f)); war_->clashes.erase(std::remove_if(war_->clashes.begin(), war_->clashes.end(), [&](const Clash& x) { return x.town == t; }), war_->clashes.end());
      const int32_t e = c.happen(Ev::GateOpened, c.player_, None, c.findPlace(PlaceKind::Gate, None), static_cast<float>(side), 3); int told = 0; if (seen) for (Person& p : c.people_) if (c.resident(p) && p.act.kind != Act::Sleep && told < 6) { c.learn(p, e, c.player_, None, 0, 1); ++told; } if (!told) c.witness(c.happen(Ev::GateOpened, None, None, c.findPlace(PlaceKind::Square, None), static_cast<float>(side), 3), c.findPlace(PlaceKind::Square, None));
      g.say(t, "Somebody opened the gate of " + c.name() + " from inside, in the night. There was hardly any fighting."); g.take(t, side, 1); if (Host* h = g.near()) h->regard = clampf(h->regard + 35, -100, 100); strife_->regard[side] = clampf(strife_->regard[side] + 30, -100, 100); strife_->regard[1 - side] = clampf(strife_->regard[1 - side] - 30, -100, 100); c.houseOf(g.me()).coin += 120;
      return {true, std::string("The bar is heavier than it looks. They come in past you without a word, very quietly, and one of them puts a purse in your hand. It is a hundred and twenty coins. ") + (told ? "Across the street somebody is standing in a doorway with a lamp, looking at you." : "Nobody saw. There is a family in Aldermoor that did this once. They are still rich.")}; }
    case WarDeed::Supply: { advance(30); Marshal g(*this); Host* h = g.near(); if (!h || !stillHere()) return {false, "They have gone."}; Town& c = g.here(); Household& u = c.houseOf(g.me()); float got = 0, pay = 0; for (Good x : {Good::Flour, Good::Bread, Good::Ale, Good::Vegetables, Good::Meat, Good::Fish}) { float& p = u.pantry[static_cast<int>(x)]; const float v = std::min(p, 20 - got); if (v <= 0) continue; p -= v; got += v; pay += v * c.price_[static_cast<int>(x)] * 1.6f; } u.coin += pay; h->bread += got / (h->men * kEat); h->regard = clampf(h->regard + 7, -100, 100); return {true, "They pay " + num(pay) + " coins for it, which is more than anybody in " + c.name() + " would. A soldier is eating before you have counted the money."}; }
    case WarDeed::Plead: { advance(40); Marshal g(*this); Host* h = g.near(); if (!h || !stillHere()) return {false, "They have gone."}; const float odds = clampf(0.3f + h->regard * 0.008f + (war_->sworn == h->side ? 0.1f : 0.0f) + static_cast<float>(war_->rank) * 0.08f, 0.05f, 0.9f); if (!g.d.chance(odds)) return {true, "\"I have " + num(h->men) + " people to feed,\" says Captain " + h->captain + ". \"Which of them would you like to tell?\""}; h->gentle = g.today() + 12; g.seen(Ev::StoodFast, 2, 2); standing(5); return {true, "Captain " + h->captain + " looks at you for some time. \"I had a street like this,\" " + (h->her ? "she" : "he") + " says. For twelve days they pay for what they take."}; }
    case WarDeed::Heal: { advance(180); Marshal g(*this); Host* h = g.near(); if (!h || !stillHere()) return {false, "They have gone."}; const float got = std::min(h->hurt, 4 + magic_->known[static_cast<size_t>(School::Mend)] * 0.12f); h->hurt -= got; h->men += got * 0.8f; h->regard = clampf(h->regard + 9, -100, 100); war_->saved += static_cast<int32_t>(got); magic_->mana = clampf(magic_->mana + 0.4f, -99, 99); return {true, "Water, bandages, and holding on to people. " + std::string(got > 6 ? "Most of the ones you see will walk again." : "One of them wants you to write a letter. You write it.")}; }
    case WarDeed::Bury: { advance(180); Marshal g(*this); if (!stillHere()) return {false, "You have to stop."}; Hold& q = g.gate(); q.dead = std::max(0.0f, q.dead - 7); magic_->mana = clampf(magic_->mana + 0.5f, -99, 99); Person& me = g.me(); me.rest = clampf(me.rest - 15, 0, 100); me.faith = clampf(me.faith + 8, 0, 100); g.seen(Ev::Buried, 0, 1); standing(3); return {true, std::string("You dig, and somebody from the other side digs beside you, and neither of you says which side that is. ") + (q.dead < 1 ? "That was the last of them." : "There are more to do tomorrow.")}; }
    default: {  // Terms
      int mins; int other; { Marshal g(*this); const Host* h = g.near(); const Host* o = war_->host(1 - h->side); other = o->at; mins = std::max(60, g.far(t, other)); } advance(std::min(1100, mins)); Marshal g(*this); Host *a = g.host(0), *b = g.host(1); if (!a || !b || a->doing == March::Road || b->doing == March::Road) return {true, "You walk half the night with a letter in your coat, and when you get there the fires are cold. They have moved."};
      const float tired = (100 - a->cheer) * 0.003f + (100 - b->cheer) * 0.003f, odds = clampf(0.02f + (a->regard + b->regard) * 0.0035f + tired + (strife_->arms[0] < 30 || strife_->arms[1] < 30 ? 0.08f : 0.0f), 0.02f, 0.75f); a->regard = clampf(a->regard + 5, -100, 100); b->regard = clampf(b->regard + 8, -100, 100);
      if (!g.d.chance(odds)) return {true, "You carry it there, and the answer back, and there is a word in the answer that ruins everything. Captain " + b->captain + " is sorry about the word. They will both read the next one more slowly."};
      const int heir = strife_->arms[1] * (1 + g.leans(0, 1) * 0.003f) > strife_->arms[0] ? 1 : 0; g.seen(Ev::PeaceMade, static_cast<float>(heir), 3); strife_->regard[0] = clampf(strife_->regard[0] + 30, -100, 100); strife_->regard[1] = clampf(strife_->regard[1] + 30, -100, 100); makePeace(heir); g.disband(); return {true, "You go back and forth between two tents until neither of them can remember which insult came first. At four in the morning they both sign it. It is a bad peace, full of holes, and everybody in the Vale is going to live in it. In a year nobody will remember who carried the letters."}; }
  }
}

// ---- standing in it. The battle itself is still decided at ten, as for everybody else; what the player does there changes who comes home
bool Region::byArmy() const {
  if (player_ < 0 || !outside_ || depths_->inside >= 0 || !war_->in(player_)) return false;
  const Site& s = sites_[ix(player_)];
  return std::fabs(static_cast<float>(s.x) + 0.5f - cell_.x) < 6 && std::fabs(static_cast<float>(s.y) + 0.5f - cell_.y) < 6;
}
std::string Region::joinRefusal(WarDeed k) const {
  if (k != WarDeed::Line && k != WarDeed::Bow && k != WarDeed::Stretcher) return "That is not done in a line.";
  const std::vector<WarDeed> can = warDeeds(); if (std::find(can.begin(), can.end(), k) == can.end()) return "There is no battle here.";
  Marshal g(const_cast<Region&>(*this)); const Clash* c = war_->clash(player_); if (c->storm && g.partOf(*c) == c->side) { if (!outside_) return "You would have to be out there, with them."; } else if (c->storm && outside_) return "That will be fought on the wall."; if (war_->part >= 0) return kPromised; if (g.me().jailUntilDay > g.today()) return "You are locked up."; if (k == WarDeed::Stretcher) return "";
  return g.partOf(*c) < 0 ? "This is between soldiers. Enlist first." : g.me().injury > 0.5f ? "You can hardly stand." : "";
}
DeedResult Region::joinBattle(WarDeed k) {
  sync(); { const std::string no = joinRefusal(k); if (!no.empty()) return {false, no}; } const float fight = armed() + wilds_->craft * 0.008f + beside(false) * 0.3f; Marshal g(*this); Clash* c = nullptr; for (Clash& x : war_->clashes) if (x.town == player_) c = &x;
  const int side = g.partOf(*c); war_->part = static_cast<int8_t>(k); war_->partSide = static_cast<int8_t>(side); war_->done[static_cast<size_t>(k)] = g.today() + 1; if (k != WarDeed::Stretcher) c->edge[side] += (k == WarDeed::Line ? 0.05f : 0.03f) + fight * 0.05f + 0.02f * static_cast<float>(war_->rank);
  if (c->storm && side == c->side) return {true, k == WarDeed::Line ? "\"Second ladder,\" says the sergeant, and gives you a spear and a shield. \"Before ten. Keep the shield over your head, and don't look down, and don't stop. Nobody can get past you if you stop.\"" : k == WarDeed::Bow ? "They give you a bow and a place behind the ladders. \"Before ten. Keep their heads down. Every one of them who is looking at you isn't pushing.\"" : "They give you a bag of clean rags. \"They fall, mostly,\" says the woman who hands them out. \"Stand back a bit from the wall. Before ten.\""};
  if (c->storm) return {true, k == WarDeed::Line ? "Somebody hands you a spear and a shield that has been on the wall since their grandmother's day. \"Up there before ten,\" they say. \"Don't let them get a leg over. And if you can reach a ladder, push.\"" : k == WarDeed::Bow ? "You are given a bow and told not to waste anything. \"Up on the wall before ten. Aim for the ones who are waiting, not the ones who are climbing. The ones who are climbing have enough to think about.\"" : "They give you a bag of clean rags, and show you where the steps are. \"Before ten,\" says the apothecary. \"We take whoever is down. Both sorts.\""};
  return {true, k == WarDeed::Line ? "\"Front row, before ten,\" says the sergeant, and gives you a spear and a shield. \"Keep the shield up. Watch the person beside you, and they will watch you.\"" : k == WarDeed::Bow ? "Somebody finds you a bow that nearly fits. \"Behind the line, before ten,\" they say. \"Shoot over our heads, please. Not at them.\"" : "They give you a bag of clean rags and a strip of white cloth for your arm. \"Everybody who is down is ours,\" says the woman who hands them out. \"Whatever coat they have on.\""};
}
float Region::struck(float hit) { if (player_ < 0) return 0; Town& c = at(player_); harm(player_, c.player_, turned(hit)); return c.P(c.player_).injury; }
DeedResult Region::leaveBattle(bool stood, int felled, int saved) {
  sync(); if (war_->part < 0 || player_ < 0) return {false, ""}; const WarDeed k = static_cast<WarDeed>(war_->part); const int side = war_->partSide; war_->part = war_->partSide = -1; if (k != WarDeed::Line && k != WarDeed::Bow && k != WarDeed::Stretcher) return {false, ""};
  Marshal g(*this); const Fought& f = war_->last; const bool fought = f.town == player_ && f.day == g.today() && !war_->clash(player_); saved = clampi(saved, 0, 40);
  if (!stood) {
    if (!fought || war_->sworn < 0 || war_->sworn != side) return {true, fought ? "They fought without you." : ""};
    ++war_->missed; if (Host* h = g.host(side)) h->regard = clampf(h->regard - 30, -100, 100); if (war_->missed <= 1) return {true, "They fought without you. Somebody kept a place for you until the horn went."};
    strife_->regard[side] = clampf(strife_->regard[side] - 30, -100, 100); war_->sworn = -1; war_->rank = war_->missed = 0; return {true, "They fought without you again. Your name has been crossed off, rather hard."};
  }
  if (!fought) return {true, "You wait all morning with your heart in your mouth, and nothing happens. Nobody knows why."};
  ++war_->battles; const bool won = f.won == side; const Host* ours = side >= 0 ? g.host(side) : nullptr; const bool over = f.storm && war_->sworn == side && ours && ours->at == player_; if (Host* h = side >= 0 ? g.host(1 - side) : nullptr; h && felled > 0) { const float n = static_cast<float>(std::min(felled, 30)); h->men = std::max(1.0f, h->men - n); h->hurt += n * 0.8f; }
  std::string x = k == WarDeed::Stretcher ? "It is over." : over ? won ? "The gate is opened from the inside, and the rest of them walk in. Somebody is already asking where the bakery is." : "The ladders are left where they fell. You walk back with whoever is walking." : !outside_ ? won ? "They are going back to their tents, all but the ones who can't. The wall holds." : "The wall doesn't hold." : won ? "You have won, they tell you." : "You have lost, and everybody who can is walking away from it."; x += " " + g.losses(); if (saved > 0) x += " " + std::string(saved == 1 ? "One more" : num(static_cast<float>(saved)) + " more") + " would have been, without you.";
  return {true, x + g.paid(k, side, won, saved)};
}

// What people say while it is going on around them, or empty.
std::string Town::warTalk(const Person& p) const {
  if (!war_ || !strife_) return "";
  const Hold q = war_->hold(index_); const int a = age(p); const uint64_t s = mix64(static_cast<uint64_t>(static_cast<uint32_t>(p.soul)) * 911u + static_cast<uint64_t>(today() / 3)); if (strife_->reign != Reign::War) return "";
  const auto pick = [&](std::initializer_list<const char*> l) { return std::string(l.begin()[s % l.size()]); };
  if (const Clash* c = war_->clash(index_)) return a < 12 ? "We're to stay in the cellar tomorrow. I'm allowed to bring one thing." : c->storm ? pick({"They're tying ladders together. You can hear them doing it. They're laughing.", "Tomorrow, over the wall. I've sharpened the bread knife. I don't know why I've told you that.", "I've told my neighbour where the money is buried. He's told me where his is. So that's both of us."}) : pick({"Two armies in one field. I planted that field.", "They'll fight in the morning. Tonight they're both asking us for onions."});
  if (q.shut) { const bool mine = (p.crown > 0) == (q.by == 1) && std::abs(int(p.crown)) > 20; if (a < 12) return pick({"If you stand on the barrel you can see their tents. I counted ninety.", "We had soup again. Mum says it's a different soup."}); if (p.food < 40) return pick({"I gave mine to the little ones. I'm not hungry. Don't look at me like that.", "There's a man selling pigeons. We haven't got any pigeons. I didn't ask."}); if (mine) return pick({"I'd have opened it. I'll stand on the wall with the rest, but I'd have opened it.", "They're on my side, out there. It doesn't feel like it when the stones land."}); return q.nerve < 32 ? pick({"How much longer? Somebody's going to say it out loud soon.", "My wall, my gate, my town. But I'm tired, and I'm so hungry I could eat the gate."}) : pick({"These walls have never fallen. I say that every night before I go to sleep.", "I had the watch from two till six. They have a fellow out there who sings. He's good.", "Nobody's been rude to anybody since the gate shut. It won't last."}); }
  if (q.by >= 0) return a < 12 ? "There are so many of them. They've got a horse with feathers on." : pick({"They asked nicely. That's what worries me.", "Noon, they said. My sister says open it. My brother's gone to look at the bar on the gate.", "Ask me after noon. I'll tell you I knew all along."});
  const Host* h = war_->in(index_); if (h && q.banner == h->side) { if (a < 12) return "A soldier showed me how to whistle with two fingers. Mum's furious."; const bool ours = (p.crown > 0) == (q.banner == 1); return h->gentle > today() ? pick({"They pay for it now. I don't know what changed. I'm not asking.", "Somebody had a word with the captain. Whoever it was can drink at my table."}) : ours ? pick({"They're our side. I keep telling myself that, when I count the chickens.", "There's two of them sleeping in my kitchen. Polite boys. They've eaten everything."}) : pick({"Six of them came for the flour. They left me a bit of paper that says I'll be paid.", "I smile at them. You should see my face when they've gone."}); }
  if (q.dead > 5) return pick({"We're still finding them. There was one in the orchard, sitting up.", "You can't tell which side they were. I've stopped trying."});
  return "";
}

bool Region::warSound() const {
  const Campaign& w = *war_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; const auto side = [](int k) { return k >= -1 && k <= 1; };
  if (w.hosts.size() > 2 || w.holds.size() > towns_.size() || w.clashes.size() > 64 || !side(w.sworn) || w.rank > 2 || w.part < -1 || w.part >= kWarDeeds || !side(w.partSide) || !side(w.last.won) || w.last.town < -1 || w.last.town >= size()) return false;
  for (const Host& h : w.hosts) if (h.side < 0 || h.side > 1 || h.doing > March::Siege || h.at < 0 || h.at >= size() || h.to < 0 || h.to >= size() || !ok(h.men, 0, 1e5f) || !ok(h.hurt, 0, 1e5f) || !ok(h.cheer, 0, 100) || !ok(h.bread, -10, 1000) || !ok(h.regard, -100, 100)) return false;
  for (const Hold& q : w.holds) if (!side(q.banner) || !side(q.by) || (q.shut && q.by < 0) || !ok(q.walls, 0, 100) || !ok(q.nerve, 0, 100) || !ok(q.dead, 0, 1e5f) || !ok(q.sway, -10, 10)) return false;
  for (const Clash& c : w.clashes) if (c.town < 0 || c.town >= size() || c.side < 0 || c.side > 1 || !ok(c.edge[0], -1, 9) || !ok(c.edge[1], -1, 9)) return false;
  return true;
}

}  // namespace hz
