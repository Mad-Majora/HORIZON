// The quarrel over the crown of Bretonnia, as it is felt in one valley: collectors, recruiters,
// speeches, empty chairs, and grain that somebody is buying and nobody will say who.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string house(int k) { return std::string("House ") + lore::kNoble[k]; }
int8_t view(float v) { return static_cast<int8_t>(clampf(v, -100, 100)); }
}  // namespace

const char* causeName(int c) { static const std::string n[3] = {house(0), house(1), "peace"}; return n[clampi(c, 0, 2)].c_str(); }
const char* bannerName(int b) { static const std::string n[kBanners] = {house(0), house(1), "the Empire", "the Union"}; return n[clampi(b, 0, 3)].c_str(); }

struct Herald {
  Region& r; Strife& w; Rng rng{1};
  explicit Herald(Region& region) : r(region), w(*region.strife_) { rng.s = w.dice; }
  ~Herald() { w.dice = rng.s; }
  Herald(const Herald&) = delete;
  Herald& operator=(const Herald&) = delete;
  Town& T(int i) { return *r.towns_[ix(i)]; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  void say(int town, const std::string& s) { w.words.push_back({today(), static_cast<int16_t>(town), s}); if (w.words.size() > 60) w.words.erase(w.words.begin()); }
  int32_t event(int t, Ev k, Id a, Id b, Id where, float amount, int weight) { Town& c = T(t); const int32_t e = c.happen(k, a, b, where, amount, weight); c.witness(e, where); return e; }
  void chronicle(const std::string& s) { History& h = *r.history_; Past p; p.id = static_cast<int32_t>(h.events.size()); p.kind = PastKind::Recent; p.year = static_cast<int16_t>(dateOf(r.now_).year); p.weight = 3; p.text = s; h.events.push_back(p); }
  bool unformed(const Person& p) const { return p.crown == 0 && p.elven == 0 && p.concord == 0; }
  static bool grown(const Town& c, const Person& p) { return p.alive && !p.player && !p.visitor && (p.inTown || p.away) && c.age(p) >= 16; }

  // Households lean together, and then somebody in each of them doesn't.
  void form(Town& c, Person& p) {
    float a = 9, b = -6, d = -10; int n = 0; float s[3] = {};
    if (p.household >= 0) for (Id m : c.houseOf(p).members) { const Person& q = c.P(m); if (m == p.id || !q.alive || unformed(q)) continue; s[0] += q.crown; s[1] += q.elven; s[2] += q.concord; ++n; }
    if (n) { const float k = 0.75f / static_cast<float>(n); a = s[0] * k; b = s[1] * k; d = s[2] * k; }
    else { a += rng.bell() * 60; b += rng.bell() * 55; d += rng.bell() * 55; const float rich = p.household >= 0 ? clampf((c.houseOf(p).coin - 250) / 400, -0.5f, 1) : 0; a -= rich * 30; d += rich * 22; }
    if (p.faction >= 0) for (int k = 0; k < 2; ++k) if (p.faction == w.pew[k]) a = a * 0.3f + (k ? 62.0f : -62.0f);
    a += rng.bell() * 34 - p.trait[Ambition] * 10; b += rng.bell() * 38 + p.trait[Openness] * 20; d += rng.bell() * 34 + p.trait[Worry] * 16 - p.trait[Courage] * 14;
    p.crown = view(a); p.elven = view(b); p.concord = view(d); if (unformed(p)) p.crown = rng.chance(0.5f) ? 3 : -3;
  }

  float lean(int t) const { const Town& c = *r.towns_[ix(t)]; float s = 0; int n = 0; for (const Person& p : c.people()) if (grown(c, p)) { s += p.crown; ++n; } return n ? s / static_cast<float>(n) : 0; }

  void begin() {
    w.queen = rng.range(34, 82); w.heat = rng.range(54, 72); w.arms[0] = rng.range(36, 56); w.arms[1] = rng.range(32, 54); w.since = today();
    const Powers& p = *r.powers_; for (int k = 0; k < 2; ++k) { int best = -1; float top = -1; for (size_t f = 0; f < p.list.size(); ++f) if (p.list[f].standing && p.list[f].kind == PowerKind::House && static_cast<int>(f) != w.pew[0]) { const float v = p.list[f].hold[0] + static_cast<float>(p.list[f].members) * 0.1f; if (v > top) { top = v; best = static_cast<int>(f); } } w.pew[k] = static_cast<int16_t>(best); }
    if (w.pew[1] >= 0 && rng.chance(0.5f)) std::swap(w.pew[0], w.pew[1]);
    for (int t = 0; t < r.size(); ++t) for (Person& q : T(t).people_) if (grown(T(t), q)) form(T(t), q);
    say(-1, std::string(lore::kQueen) + " is dying, and has not named an heir. " + house(0) + " has the better claim on paper. " + house(1) + " has the love of the towns.");
    if (w.pew[0] >= 0 && w.pew[1] >= 0) say(0, p.list[ix(w.pew[0])].name + " and " + p.list[ix(w.pew[1])].name + " have stopped sharing a pew in " + T(0).name() + ". One is for " + house(0) + ", the other for " + house(1) + ".");
    if (r.size() > 1) say(1, "Somebody is buying up grain in " + T(1).name() + ", and nobody will say who.");
    if (r.size() > 2) say(2, "There is a half-elven recruiter and an Imperial one in " + T(2).name() + ", drinking in the same inn.");
    if (r.size() > 3) say(3, T(3).name() + " is selling more charcoal than any winter needs. Forges burn charcoal.");
  }

  // ---- the signs of it
  // Somebody says what they think where everyone can hear. Those who like them come round a little, and those who don't go the other way.
  int spoken(int t, Id who, int what, Id where) {  // what: 0 Valcourt, 1 Ysmere, 2 peace, 3 leave the Concord, 4 stay in it, 5 join the Union, 6 never the Union
    Town& c = T(t); event(t, Ev::Spoke, who, None, where, static_cast<float>(what), 1); int heard = 0; const Person& a = c.P(who);
    for (Id i : std::vector<Id>(c.L(where).occupants)) { Person& q = c.P(i); if (i == who || q.player || q.visitor || !c.awakeHere(q, where) || c.age(q) < 16) continue; ++heard; const Rel* k = c.findRel(i, who); const float like = clampf((k ? k->affection * 0.5f + k->respect * 0.5f + k->trust * 0.3f : 0.0f) * 0.02f + a.trait[Sociability] * 0.3f + 0.35f, -0.8f, 1.6f) * 5;
      int8_t& v = what < 2 ? q.crown : what < 5 ? q.concord : q.elven; const float to = what == 1 || what == 4 || what == 5 ? 1.0f : -1.0f;
      if (what == 2) { q.crown = view(static_cast<float>(q.crown) * (1 - 0.05f * std::max(0.0f, like))); continue; }
      const bool against = static_cast<float>(v) * to < -25; v = view(static_cast<float>(v) + to * like);
      if (against) { Rel& m = c.rel(i, who); m.affection = clampf(m.affection - 4, -100, 100); } else if (static_cast<float>(v) * to > 20) { Rel& m = c.rel(i, who); m.affection = clampf(m.affection + 2, -100, 100); m.respect = clampf(m.respect + 2, -100, 100); } }
    return heard;
  }
  bool speech() {
    const int t = rng.below(r.size()); Town& c = T(t); Id best = None; float top = 0.9f; int what = 0;
    for (const Person& p : c.people_) { if (!grown(c, p) || !p.inTown || c.age(p) < 18 || c.asleep(p) || p.act.place < 0 || p.arriveT > r.now_ || p.jailUntilDay > c.today()) continue; const PlaceKind k = c.L(p.act.place).kind; if (k != PlaceKind::Square && k != PlaceKind::Tavern && k != PlaceKind::Temple) continue; if (c.L(p.act.place).occupants.size() < 4) continue;
      const int v[3] = {std::abs(int(p.crown)) * 13 / 10, std::abs(int(p.concord)), std::abs(int(p.elven))}; const int m = v[0] >= v[1] && v[0] >= v[2] ? 0 : v[1] >= v[2] ? 1 : 2; const float s = static_cast<float>(v[m]) / 60 + p.trait[Courage] * 0.5f + p.trait[Sociability] * 0.5f + rng.unit() * 0.5f;
      if (s > top) { top = s; best = p.id; what = m == 0 ? (p.crown > 0 ? 1 : 0) : m == 1 ? (p.concord > 0 ? 4 : 3) : (p.elven > 0 ? 5 : 6); } }
    if (best < 0) return false;
    spoken(t, best, what, c.P(best).act.place); w.heat = clampf(w.heat + 0.5f, 0, 100); return true;
  }
  bool collector() {
    const int t = rng.below(r.size()); Town& c = T(t); if (c.founder_ || c.treasury_ < 120) return false; const float v = std::min(c.treasury_ * 0.07f, 60 + 260 * c.scale_); c.treasury_ -= v; w.levied += v;
    const Id gate = c.findPlace(PlaceKind::Square, None); event(t, Ev::Levied, None, None, gate, v, 2); for (Person& p : c.people_) if (grown(c, p)) p.concord = view(static_cast<float>(p.concord) - 2.5f);
    say(t, "The Empire's collectors came to " + c.name() + " and left with " + std::to_string(static_cast<int>(v)) + " coins, to keep the peace with."); return true;
  }
  bool buyer() {  // grain and charcoal, for two armies that do not exist yet
    const bool wood = r.size() > 3 && rng.chance(0.45f); const int t = wood ? 3 : r.size() > 1 && rng.chance(0.7f) ? 1 : rng.below(r.size()); Town& c = T(t); const Good g = wood ? Good::Wood : Good::Flour; float got = 0, paid = 0;
    for (Business& b : c.businesses_) { float& s = b.stock[static_cast<int>(g)]; if (b.civic || b.owner < 0 || s < 24 || !b.open) continue; const float each = c.price_[static_cast<int>(g)] * 1.15f, q = std::min(s * 0.25f, 260 / each), coin = q * each; s -= q; b.coin += coin; got += q; paid += coin; }
    if (got < 12) return false;
    c.price_[static_cast<int>(g)] *= 1.12f; event(t, Ev::BoughtUp, None, None, c.findPlace(PlaceKind::Square, None), static_cast<float>(g), 1); w.arms[rng.below(2)] += 0.6f;
    if (rng.chance(0.4f)) say(t, "A buyer nobody knew paid " + std::to_string(static_cast<int>(paid)) + " coins for " + (wood ? "wood and charcoal" : "flour") + " in " + c.name() + ", and would not give a name.");
    return true;
  }
  // Somebody's son or daughter takes the coin.
  bool recruit(bool hard) {
    size_t all = 0; for (int t = 0; t < r.size(); ++t) all += static_cast<size_t>(T(t).stats().population); if (w.gone.size() * (hard ? 22u : 60u) > all) return false;
    for (int tries = 0; tries < 6; ++tries) {
      const int t = r.size() > 2 && rng.chance(0.3f) ? 2 : rng.below(r.size()); Town& c = T(t); Id best = None; float top = 1.0f;
      for (const Person& p : c.people_) { const int a = c.age(p); if (!grown(c, p) || a < 18 || a > 36 || p.id == c.mayor_ || !r.canGo(t, p) || (p.business >= 0 && c.B(p.business).owner == p.id) || (p.partner >= 0 && c.P(p.partner).player)) continue; bool child = false; for (Id k : p.children) child = child || (c.P(k).alive && c.age(c.P(k)) < 14); if (child) continue;
        const float s = (p.business < 0 ? 0.6f : 0.0f) + p.trait[Courage] * 0.6f + p.trait[Ambition] * 0.3f + static_cast<float>(std::max({std::abs(int(p.crown)), std::abs(int(p.elven)), std::abs(int(p.concord))})) * 0.008f + rng.unit() * 0.6f + (hard ? 0.3f : 0.0f); if (s > top) { top = s; best = p.id; } }
      if (best < 0) continue;
      Person& p = c.P(best); const int side = std::abs(int(p.crown)) + 20 >= std::abs(int(p.elven)) || hard ? (p.crown > 0 ? 1 : 0) : p.elven > 45 ? 3 : p.concord > 30 ? 2 : p.crown > 0 ? 1 : 0;
      const Id from = c.findPlace(PlaceKind::Square, None); const int32_t e = event(t, Ev::Enlisted, best, None, from, static_cast<float>(side), 2); c.noteLife(best, e); if (p.household >= 0) { c.houseOf(p).coin += 30; for (Id m : c.houseOf(p).members) if (m != best && c.P(m).inTown) c.learn(c.P(m), e, None, None, 0, 1); }
      r.depart(t, best, Why::Soldiering); w.gone.push_back({p.soul, static_cast<int16_t>(t), best, static_cast<uint8_t>(side), today()}); if (side < 2) w.arms[side] = clampf(w.arms[side] + 1, 0, 100); return true;
    }
    return false;
  }
  void discharge(size_t i, bool dead) {
    const Soldier s = w.gone[i]; w.gone.erase(w.gone.begin() + static_cast<std::ptrdiff_t>(i)); Town& c = T(s.town); Person& p = c.P(s.who); if (!p.alive || !p.away) return; const Id gate = c.findPlace(PlaceKind::Gate, None);
    if (!dead) { r.homecome(s.town, s.who); ++w.home; const int32_t e = event(s.town, Ev::HomeFromWar, s.who, None, gate, static_cast<float>(s.banner), 2); c.noteLife(s.who, e); if (p.household >= 0) for (Id m : c.houseOf(p).members) if (m != s.who) { c.learn(c.P(m), e, None, None, 0, 1); c.P(m).joy = clampf(c.P(m).joy + 20, 0, 100); } return; }
    const int32_t e = event(s.town, Ev::FellInWar, None, s.who, gate, static_cast<float>(s.banner), 3); c.noteLife(s.who, e); if (p.household >= 0) for (Id m : c.houseOf(p).members) if (m != s.who && c.P(m).inTown) c.learn(c.P(m), e, None, None, 0, 1); p.away = false; c.die(p); ++w.dead;
  }

  // ---- the crown itself
  void settle(Ending how, int side) {
    w.reign = Reign::Settled; w.ending = how; w.heir = static_cast<int8_t>(side); w.since = today(); w.heat = how == Ending::Won ? 40.0f : 24.0f; const std::string a = house(side), b = house(1 - side);
    const std::string s = how == Ending::Named ? std::string(lore::kQueen) + " had named " + a + " before the end, and " + b + " bent the knee. " + lore::kLand + " has a new ruler, and no war" : how == Ending::Wed ? a + " and " + b + " married their heirs to each other. " + a + " wears the crown, and " + b + " chose the music" : how == Ending::Yielded ? b + " would not burn the country for a chair, and stood aside. " + a + " has the crown" : a + " won the war for the crown. It cost " + lore::kLand + " more than either house was worth";
    say(-1, s + "."); chronicle(s); while (!w.gone.empty()) discharge(w.gone.size() - 1, false);
    for (int t = 0; t < r.size(); ++t) { Town& c = T(t); if (c.player_ >= 0) { const Id sq = c.findPlace(PlaceKind::Square, None); event(t, Ev::Crowned, None, None, sq, static_cast<float>(side), 3); } for (Person& p : c.people_) if (grown(c, p)) { const float k = static_cast<float>(p.crown) * (side ? 1.0f : -1.0f); p.joy = clampf(p.joy + (how == Ending::Won ? 2.0f : 10.0f) + k * 0.08f, 0, 100); } }
    if (w.regard[side] > 40 && r.player_ >= 0) { Town& c = T(r.player_); if (c.player_ >= 0) { const float gift = std::min(400.0f, w.regard[side] * 4); c.houseOf(c.P(c.player_)).coin += gift; say(-1, a + " does not forget who stood up for it. A purse of " + std::to_string(static_cast<int>(gift)) + " coins came for you, with a seal on it."); } }
  }
  void war() { w.reign = Reign::War; w.since = today(); w.nextBattle = today() + rng.between(6, 16); w.heat = 95; const std::string s = house(0) + " and " + house(1) + " are at war for the crown of " + lore::kLand; say(-1, s + "."); chronicle(s);
    for (int t = 0; t < r.size(); ++t) { Town& c = T(t); event(t, Ev::WarBegan, None, None, c.findPlace(PlaceKind::Square, None), 0, 3); for (Person& p : c.people_) if (p.inTown && !p.player && !p.visitor && c.age(p) > 6) { p.mood = clampf(p.mood - 8, -100, 100); p.joy = clampf(p.joy - 8, 0, 100); } } }
  void battle() {
    static const char* const at[] = {"Two Fords", "the Cider Road", "Nine Acre", "the Duke's Wood", "Ashen Cross", "the Long Hedge", "Penny Bridge", "the Burnt Mill"}; const float odds = clampf(0.5f + (w.arms[1] - w.arms[0]) * 0.012f, 0.1f, 0.9f); const int won = rng.chance(odds) ? 1 : 0, lost = 1 - won; ++w.battles[won];
    w.arms[lost] = clampf(w.arms[lost] - rng.range(8, 18), 0, 100); w.arms[won] = clampf(w.arms[won] - rng.range(3, 9), 0, 100); int fell = 0;
    for (size_t i = w.gone.size(); i-- > 0;) { const int b = w.gone[i].banner; if (rng.chance(b == lost ? 0.085f : b == won ? 0.04f : 0.02f)) { discharge(i, true); ++fell; } }
    for (float& t : r.magic_->temper) t = clampf(t - 3, -100, 100);  // and people remember who was casting
    r.magic_->mana -= 6 * (1 + r.magic_->mana * 0.01f);  // battle magic leaves the Mana darker than it found it
    say(-1, house(won) + " beat " + house(lost) + " at " + at[rng.below(8)] + ". " + (fell == 0 ? "Nobody from the Vale was killed." : fell == 1 ? "One of the dead was from the Vale." : std::to_string(fell) + " of the dead were from the Vale.")); w.nextBattle = today() + rng.between(9, 24);
    if (w.arms[lost] < 12 || today() - w.since > 320) settle(Ending::Won, w.arms[0] > w.arms[1] ? 0 : 1);
  }
  int favoured() { float s = w.arms[1] - w.arms[0]; for (int t = 0; t < r.size(); ++t) s += lean(t) * 0.25f / static_cast<float>(r.size()) * 2; return rng.chance(clampf(0.5f + s * 0.008f, 0.12f, 0.88f)) ? 1 : 0; }

  void daily() {
    const int32_t day = today(); const bool over = w.reign == Reign::Settled;
    const float rest = over ? 14.0f : w.reign == Reign::War ? 95.0f : w.reign == Reign::Empty ? 78.0f : 62.0f + (40 - std::min(40.0f, w.queen)) * 0.35f; w.heat = clampf(w.heat + (rest - w.heat) * 0.03f + rng.bell() * 1.2f, 0, 100);
    for (float& a : w.arms) a = clampf(a + (over ? -0.1f : w.reign == Reign::War ? 0.12f : 0.06f), 0, 100);
    if (day % 7 == 0) { for (int t = 0; t < r.size(); ++t) for (Person& p : T(t).people_) if (grown(T(t), p) && unformed(p)) form(T(t), p);
      if (!over && w.pew[0] >= 0 && w.pew[1] >= 0) { std::vector<Power>& l = r.powers_->list; if (l[ix(w.pew[0])].standing && l[ix(w.pew[1])].standing) for (int k = 0; k < 2; ++k) { float& s = l[ix(w.pew[k])].stance[ix(w.pew[1 - k])]; s = clampf(s - w.heat * 0.03f, -100, 100); } }
      for (const Soldier& s : w.gone) { Town& c = T(s.town); if (c.P(s.who).household >= 0) c.houseOf(c.P(s.who)).coin += 7; } }  // pay, sent home
    for (size_t i = w.gone.size(); i-- > 0;) { const Person& p = T(w.gone[i].town).P(w.gone[i].who); if (!p.alive || !p.away) w.gone.erase(w.gone.begin() + static_cast<std::ptrdiff_t>(i)); else if (w.gone[i].banner > 1 && day - w.gone[i].since > 120 && rng.chance(0.02f)) discharge(i, false); }
    if (!over) { const float k = w.heat / 100; if (rng.chance(k * 0.4f)) speech(); if (rng.chance(0.045f)) collector(); if (rng.chance(k * 0.14f)) buyer(); if (rng.chance(w.reign == Reign::War ? 0.55f : k * 0.12f)) recruit(w.reign == Reign::War); }
    switch (w.reign) {
      case Reign::Dying:
        w.queen -= rng.range(0.05f, 0.62f); if (rng.chance(0.012f)) w.queen += rng.range(3, 9);  // some mornings she sits up and asks for soup
        if (w.heir < 0 && w.queen < 40 && rng.chance(0.008f)) { w.heir = static_cast<int8_t>(favoured()); say(-1, std::string(lore::kQueen) + " has named " + house(w.heir) + ". " + house(1 - w.heir) + " says she was not in her right mind."); }
        if (rng.chance(0.0006f * (100 - w.heat) / 40)) return settle(Ending::Wed, favoured());
        if (w.queen > 0) break;
        say(-1, std::string(lore::kQueen) + " is dead. Every bell in " + lore::kLand + " rang until morning."); chronicle(std::string(lore::kQueen) + " died"); w.queen = 0; w.reign = Reign::Empty; w.since = day; w.heat = clampf(w.heat + 10, 0, 100);
        if (w.heir >= 0 && rng.chance(clampf(1.1f - w.heat / 100, 0.12f, 0.8f))) settle(Ending::Named, w.heir);
        break;
      case Reign::Empty: {
        const float wait = static_cast<float>(day - w.since);
        if (rng.chance(0.003f + std::max(0.0f, 70 - w.heat) * 0.0006f)) settle(Ending::Wed, favoured());
        else if (wait > 8 && rng.chance(std::max(0.0f, w.heat - 48) * 0.0013f)) war();
        else if (wait > 20 && rng.chance(std::fabs(w.arms[0] - w.arms[1]) * 0.0007f)) settle(Ending::Yielded, w.arms[0] > w.arms[1] ? 0 : 1);
        break; }
      case Reign::War: if (day >= w.nextBattle) battle(); else if (std::min(w.arms[0], w.arms[1]) < 12 || day - w.since > 320) settle(Ending::Won, w.arms[0] > w.arms[1] ? 0 : 1); break;
      default: break;
    }
  }
};

void Region::stirStrife(uint64_t seed) { strife_ = std::make_unique<Strife>(); strife_->dice = mix64(seed ^ 0x43524f574eULL); { Herald h(*this); h.begin(); } for (auto& t : towns_) t->strife_ = strife_.get(); }
void Region::soldiersFall(int lost) { Herald h(*this); for (size_t i = strife_->gone.size(); i-- > 0;) { const int b = strife_->gone[i].banner; if (b < 2 && h.rng.chance(b == lost ? 0.085f : 0.03f)) h.discharge(i, true); } }
void Region::chronicle(const std::string& s) { Herald(*this).chronicle(s); }
void Region::makePeace(int heir) { Herald(*this).settle(Ending::Yielded, heir); }
void Region::strifeDaily() { Herald h(*this); h.daily(); }
float Region::crownLean(int t) const { return t < 0 || t >= size() ? 0 : Herald(const_cast<Region&>(*this)).lean(t); }

DeedResult Region::speakFor(Cause what) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "There is nobody here to hear it."};
  Strife& w = *strife_; Town& c = at(player_); Person& me = c.P(c.player_); if (w.reign == Reign::Settled) return {false, "That is over. People are tired of it."};
  if (c.outcast()) return {false, "Nobody here will stand and listen to you."};
  const int32_t day = static_cast<int32_t>(now_ / kDay); if (w.spoke == day) return {false, "You have said your piece today."};
  const Id sq = c.findPlace(PlaceKind::Square, None); if (!c.placed_) { const DeedResult go = c.goTo(sq); if (!go.ok) return go; } else if (!c.placePlayer(sq)) return {false, "You are not in " + c.name() + "."};
  w.spoke = day; const int k = clampi(static_cast<int>(what), 0, 2); int heard = 0; { Herald h(*this); heard = h.spoken(player_, me.id, k, sq); }
  const float weight = std::min(1.0f, static_cast<float>(heard) / 12);
  if (k < 2) { w.regard[k] = clampf(w.regard[k] + 2 + 6 * weight, -100, 100); w.regard[1 - k] = clampf(w.regard[1 - k] - 2 - 5 * weight, -100, 100); w.arms[k] = clampf(w.arms[k] + weight, 0, 100); w.heat = clampf(w.heat + 2 * weight, 0, 100); } else w.heat = clampf(w.heat - 3.5f * weight, 0, 100);
  c.advance(25); const std::string who = causeName(k);
  return {true, heard == 0 ? "You say it all to an empty square, and a dog." : (k == 2 ? "You talk about the last time, and who didn't come home from it. " : "You stand on the step and speak for " + who + ". ") + std::string(heard == 1 ? "One person hears you out." : std::to_string(heard) + " people stop to listen.") + (k < 2 && weight > 0.5f ? " Some of them nod. Some of them will remember your face." : "")};
}
DeedResult Region::fund(Cause what, int coin) {
  sync(); Strife& w = *strife_; const int k = static_cast<int>(what); if (k > 1 || player_ < 0) return {false, "There is nobody collecting for that."}; if (w.reign == Reign::Settled) return {false, "That is over."}; if (outside_ || depths_->inside >= 0) return {false, "Not from out here."};
  Town& c = at(player_); Household& h = c.houseOf(c.P(c.player_)); const float v = static_cast<float>(std::max(1, coin)); if (h.coin < v) return {false, "You do not have that much."};
  h.coin -= v; w.arms[k] = clampf(w.arms[k] + v / 45, 0, 100); w.regard[k] = clampf(w.regard[k] + v / 8, -100, 100); return {true, "Somebody in " + c.name() + " who has never told you their name takes the purse, and thanks you on behalf of " + causeName(k) + "."};
}

// "Is there going to be a war?"
std::string Town::strifeTalk(const Person& p) const {
  if (!strife_) return "War? With who?";
  if (std::string t = warTalk(p); !t.empty()) return t;
  const Strife& w = *strife_; const int a = age(p); const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 733u + static_cast<uint64_t>(w.reign) * 7u + 3u); const std::string val = house(0), ysm = house(1), mine = p.crown > 0 ? ysm : val, other = p.crown > 0 ? val : ysm;
  if (a < 12) return w.reign == Reign::War ? "My dad says it won't come here. He says it a lot." : s % 2 ? "We play Valcourts and Ysmeres. Nobody wants to be the Queen, because you just have to lie there." : "I'm not allowed to ask about that at supper any more.";
  for (const Soldier& g : w.gone) if (g.town == index_ && p.household >= 0 && P(g.who).household == p.household) { const std::string n = P(g.who).given; return w.reign == Reign::War ? n + "'s out there, with " + bannerName(g.banner) + ". I keep the chair pulled out. Don't ask me who's right." : n + " took the coin from " + bannerName(g.banner) + ". There's been one letter. It said the food was good, so I know something's wrong."; }
  if (w.reign == Reign::Settled) { const bool glad = (w.heir == 1) == (p.crown > 0) || std::abs(int(p.crown)) < 15; return w.ending == Ending::Won ? (glad ? "We won, they tell me. I've been to the graveyard. I couldn't tell you which ones were on our side." : "We've a ruler I didn't want, and a field full of people who can't say either way. I'll pay the tax. That's all they'll get.") : w.ending == Ending::Wed ? "They married it better. All that, and it was a wedding. I'd laugh, if I'd any breath left." : glad ? "It's done, and nobody burned anything. I'd have taken a worse ruler for that." : "It isn't who I'd have had. But there's bread, and everybody's home."; }
  std::string t;
  const char* const now = w.reign == Reign::War ? (s % 2 ? "It's here. You can't see it from the square yet, but it's here. " : "There's been more bells for the dead this month than for weddings. ") : w.reign == Reign::Empty ? (s % 2 ? "There's nobody in the chair. Everyone's being so polite. That's what frightens me. " : "The Queen's gone, and nobody's said who's next. You could cut the air with a spoon. ") : w.heat > 66 ? (s % 3 == 0 ? "Of course there is. Nobody buys that much charcoal for the cold. " : s % 3 == 1 ? "Everyone says no, and then they go and count their flour. " : "You can smell it. Like before snow. ") : (s % 2 ? "Not while the old Queen's breathing. After that, don't ask me. " : "They've been saying so since I was small. They've never said it this quietly. ");
  t = now; const int c = std::abs(int(p.crown)), e = std::abs(int(p.elven)), d = std::abs(int(p.concord));
  if (c < 18 && e < 22 && d < 22) return t + (s % 2 ? "I don't mind who sits in the chair. I mind who comes to the door." : "They'll both want my barley, and neither of them will want it dearly.");
  if (e > c && e > d) return t + (p.elven > 0 ? (s % 2 ? "Everton's asked us to come home. That was the word. Home. I cried, and I'm not ashamed of it." : "There's worse things than a Union. My people built half of what's beautiful in this country.") : (s % 2 ? "And if anybody says Union to me, I'll ask them who carried the stone for the last one." : "Everton calls it family. I've read what the old Union called family."));
  if (d > c) return t + (p.concord > 0 ? (s % 2 ? "I pay the Empire's tax and I don't grumble. Two hundred years, and nobody's sacked us. That's what it's for." : "Leave the Concord, they say. And then who comes, when it's our bridge?") : (s % 2 ? "They've put the Concord tax up again, to keep the peace. Whose peace? I've not met it." : "The Empire wants whichever of them will go on paying. I want the other one."));
  if (p.crown > 0) return t + (s % 3 == 0 ? "I'm for Ysmere. They're one of us, and they don't pretend they're not." : s % 3 == 1 ? "An Ysmere stood in the flood with a bucket, same as everybody. I've never seen a Valcourt with wet feet." : "Ysmere. And I know what it says on the paper. I can read.");
  return t + (s % 3 == 0 ? "Valcourt's got the claim. If a claim doesn't count, then neither does my lease." : s % 3 == 1 ? "I'd sooner have a cold king with the law behind him than a kind one without. Valcourt." : "House Valcourt's paid soldiers on time for three hundred years. You'd be surprised how far that goes.");
}

bool Region::strifeSound() const {
  const Strife& w = *strife_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; };
  if (w.reign > Reign::Settled || w.ending > Ending::Won || w.heir < -1 || w.heir > 1 || (w.reign == Reign::Settled && w.heir < 0) || !ok(w.queen, -5, 200) || !ok(w.heat, 0, 100) || !ok(w.levied, 0, 1e9f) || w.words.size() > 200 || w.gone.size() > 5000) return false;
  for (int k = 0; k < 2; ++k) if (!ok(w.arms[k], 0, 110) || !ok(w.regard[k], -100, 100) || w.pew[k] < -1 || w.pew[k] >= static_cast<int>(powers_->list.size())) return false;
  for (const Soldier& s : w.gone) if (s.banner >= kBanners || s.town < 0 || s.town >= size() || s.who < 0 || s.who >= static_cast<Id>(town(s.town).people_.size())) return false;
  for (const Word& s : w.words) if (s.town < -1 || s.town >= size()) return false;
  return true;
}

}  // namespace hz
