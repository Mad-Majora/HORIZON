// Founding a settlement, and what comes of it. The place is a settlement like any other from its first day:
// the same people, trades, prices, news and quarrels. What is different is that there is nothing there yet.
#include "horizon/region.h"
#include <algorithm>
#include <cmath>

namespace hz {
namespace {
using K = PlaceKind;
size_t ix(int i) { return static_cast<size_t>(i); }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
constexpr float kStake = 100; constexpr int kMostColonies = 12;
constexpr float kTax[3] = {0.0f, 0.06f, 0.16f};
K tradeOf(Living l) { return l == Living::Fishing ? K::Fishery : l == Living::Mining ? K::Mine : l == Living::Logging ? K::Woodcutter : l == Living::Herding ? K::Pasture : K::Farm; }
struct Around { int land[7] = {}; int sea2 = 0, river2 = 0; };
Around groundAt(const RegionMap& m, int x, int y) {
  Around g; for (int j = -4; j <= 4; ++j) for (int i = -4; i <= 4; ++i) {
    if (x + i < 0 || y + j < 0 || x + i >= m.n || y + j >= m.n) continue;
    const Land l = m.at(x + i, y + j); ++g.land[static_cast<int>(l)];
    if (std::abs(i) <= 2 && std::abs(j) <= 2) { g.sea2 += l == Land::Sea; g.river2 += l == Land::River; }
  }
  return g;
}
int of(const Around& g, Land l) { return g.land[static_cast<int>(l)]; }
float plentyOf(const Around& g) { return clampf(4 + static_cast<float>(of(g, Land::Forest)) * 0.16f + static_cast<float>(of(g, Land::Meadow)) * 0.12f + static_cast<float>(of(g, Land::Plain)) * 0.07f + static_cast<float>(of(g, Land::Hill)) * 0.05f + static_cast<float>(std::min(12, of(g, Land::River) + of(g, Land::Sea))) * 0.6f, 5, 22); }
std::string kindName(K k) { std::string s = placeKindName(k); for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32); return s; }
bool goodName(const std::string& s) { if (s.size() < 2 || s.size() > 28) return false; for (char c : s) if (static_cast<unsigned char>(c) < 32 || c == '"' || c == '<' || c == '>') return false; return s.front() != ' ' && s.back() != ' '; }
}  // namespace

const char* colonyStage(int stage) { return stage <= 0 ? "camp" : stage == 1 ? "hamlet" : "village"; }

int Region::colonyOf(int t) const { for (size_t i = 0; i < realm_->list.size(); ++i) if (realm_->list[i].town == t) return static_cast<int>(i); return -1; }

// ---------------------------------------------------------------- the ground

std::vector<Living> Region::livingsAt(Vec2 cell) const {
  const Around g = groundAt(map_, static_cast<int>(cell.x), static_cast<int>(cell.y)); constexpr int kLivings = 6; static_assert(static_cast<int>(Living::Herding) < kLivings); float v[kLivings] = {};
  v[static_cast<int>(Living::Farming)] = static_cast<float>(of(g, Land::Plain) + of(g, Land::Meadow)) / 18;
  v[static_cast<int>(Living::Fishing)] = static_cast<float>(g.sea2) / 2 + static_cast<float>(g.river2) / 4;
  v[static_cast<int>(Living::Mining)] = static_cast<float>(of(g, Land::Hill) + 2 * of(g, Land::Mountain)) / 14;
  v[static_cast<int>(Living::Logging)] = static_cast<float>(of(g, Land::Forest)) / 16;
  v[static_cast<int>(Living::Herding)] = static_cast<float>(of(g, Land::Meadow) + of(g, Land::Hill)) / 20;
  std::vector<Living> out;
  for (int k = 0; k < kLivings; ++k) { int best = -1; for (int i = 0; i < kLivings; ++i) if (v[i] >= 1 && (best < 0 || v[i] > v[best])) best = i; if (best < 0) break; out.push_back(static_cast<Living>(best)); v[best] = 0; }
  if (out.empty()) out.push_back(Living::Farming);
  return out;
}

std::string Region::groundText(Vec2 cell) const {
  const Around g = groundAt(map_, static_cast<int>(cell.x), static_cast<int>(cell.y)); const float p = plentyOf(g);
  std::string s = g.sea2 ? "The sea is close enough to hear." : g.river2 ? "There is a river to drink from." : of(g, Land::River) ? "Water is a walk away." : "There is no river near, so somebody will be digging a well.";
  s += of(g, Land::Forest) > 14 ? " There is timber for the taking." : of(g, Land::Forest) > 3 ? " There are a few trees." : " There is hardly a tree, and timber will have to be brought.";
  return s + (p > 15 ? " The country would feed a good many people before anyone ploughed it." : p > 9 ? " The country would feed a dozen people or so before anyone ploughed it." : " It is thin country, and would feed a few at most.");
}

int Region::foundMinutes(Vec2 cell) const {
  if (player_ < 0) return -1;
  const Vec2 me = playerCell(); const float dx = cell.x - me.x, dy = cell.y - me.y; return trek(static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm * 19) + 5);
}

std::string Region::whyNotFound(Vec2 cell) const {
  const int n = map_.n; if (player_ < 0 || !(cell.x >= 0 && cell.y >= 0 && cell.x < static_cast<float>(n) && cell.y < static_cast<float>(n))) return "There is nowhere to go.";
  const int x = static_cast<int>(cell.x), y = static_cast<int>(cell.y); const Land l = map_.at(x, y);
  if (depths_->inside >= 0) return "Not from in here.";
  if (l == Land::Sea) return "That is the sea.";
  if (l == Land::River) return "That is in the river.";
  if (l == Land::Mountain) return "It is too steep to build on.";
  if (x < 5 || y < 5 || x >= n - 5 || y >= n - 5) return "That is the edge of the country anybody knows.";
  for (const Site& s : sites_) if ((s.x - x) * (s.x - x) + (s.y - y) * (s.y - y) < 64) return "That is " + s.name + "'s land. Go a little further out.";
  for (const Landmark& m : sights_->list) if (std::abs(m.x - x) <= 1 && std::abs(m.y - y) <= 1) return "Nobody would live that close to " + m.name + ".";
  if (static_cast<int>(realm_->list.size()) >= kMostColonies) return "You have started places enough.";
  const Town& c = town(player_); if (c.houseOf(c.P(c.player_)).coin < kStake) return "You need " + coinText(kStake) + " for tools, rope, seed and canvas.";
  if (c.P(c.player_).injury > 0.6f) return "You are too badly hurt to go anywhere.";
  Road r; return trackTo(x, y, -1, r) < 0 ? "Nobody could ever walk there." : "";
}

DeedResult Region::found(Vec2 cell, const std::string& name, Living living) {
  sync(); if (const std::string no = whyNotFound(cell); !no.empty()) return {false, no};
  if (!goodName(name)) return {false, "Give it a name people can say."};
  for (const Site& s : sites_) if (s.name == name) return {false, "There is a " + name + " already."};
  for (const OldPlace& p : history_->places) if (p.name == name) return {false, "There was a " + name + " once. People would talk."};
  const std::vector<Living> can = livingsAt(cell); if (std::find(can.begin(), can.end(), living) == can.end()) return {false, "The ground there won't give a living that way."};
  if (wilds_->facing >= 0) return {false, facingText()};
  const int mins = foundMinutes(cell); if (outside_ ? mins > 40 : mins > 720) return {false, outside_ ? "Go there first." : "That is more than a day's walk. Get closer first."};
  { Town& a = at(player_); a.houseOf(a.P(a.player_)).coin -= kStake; }
  if (!outside_) { leaveTown(); advance(mins); }
  const int from = player_, t = settleAt(static_cast<int>(cell.x), static_cast<int>(cell.y), name, living);
  outside_ = false; wilds_->facing = -1; wilds_->bound = -1; enterTown(t); std::string home = homeFromTheWild();
  Town& c = at(t); c.treasury_ = kStake; const Id green = c.findPlace(K::Square, None); Person& me = c.P(c.player_);
  if (c.placed_) c.placePlayer(green); else { std::vector<Id>& o = c.L(me.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me.id), o.end()); me.act.place = green; c.L(green).occupants.push_back(me.id); }
  const int32_t e = c.happen(Ev::Founded, me.id, None, green, 0, 3); c.noteLife(me.id, e); me.joy = 100;
  Colony& w = realm_->list.back(); w.diary.push_back("You drove a stake into the ground and said the name out loud. Nobody was there to hear it."); chooseNext(w);
  // Somebody always follows. The nearest settlement hears first.
  for (int k = 0; k < 2; ++k) {
    int src = -1; Id who = None; float best = -20;
    for (int i = 0; i < size(); ++i) {
      const float far = i == t || colonyOf(i) >= 0 ? -1 : static_cast<float>(minutesBetween(i, t)); if (far < 0) continue; const Town& a = town(i);
      for (const Household& h : a.households_) {
        if (h.members.empty() || h.guest || h.members.size() > 4) continue;
        const float s = wander(i, h.id, nullptr) - far * 0.04f + (i == from ? 5.0f : 0.0f); bool off = false; for (const Journey& j : journeys_) off = off || (j.from == i && a.P(j.party[0]).household == h.id); if (!off && s > best) { best = s; src = i; who = h.id; }
      }
    }
    if (who < 0) break;
    const std::vector<Id> all = town(src).households_[ix(who)].members; const std::string party = town(src).fullName(all[0]) + (all.size() > 1 ? " and family" : ""); if (send(Errand::Moving, src, t, all, 0, {})) diaryOf(realm_->list.back(), party + " heard about it and set out from " + town(src).name_ + " the same day.");
  }
  watchPlayer(); return {true, "You drive a stake into the ground and say the name out loud: " + name + ". For now it is a stake, a rope and some canvas. Next it needs people." + (home.empty() ? "" : " " + home)};
}

// Everything in the region that is counted settlement by settlement has to make room for one more.
int Region::settleAt(int x, int y, const std::string& name, Living living) {
  const int t = size(); const int32_t day = static_cast<int32_t>(now_ / kDay); Realm& w = *realm_; w.dice = mix64(w.dice + static_cast<uint64_t>(t));
  Road r; const int near = trackTo(x, y, -1, r);
  std::vector<float> flow(ix(t + 1) * ix(t + 1) * static_cast<size_t>(kGoods), 0); for (int a = 0; a < t; ++a) for (int b = 0; b < t; ++b) for (int g = 0; g < kGoods; ++g) flow[ix(((a * (t + 1)) + b) * kGoods + g)] = flow_[ix((a * t + b) * kGoods + g)];
  flow_.swap(flow); sites_.push_back({name, SiteKind::Village, living, x, y});
  History& h = *history_;  // the settlements of today come before the lost ones
  const auto up = [&](int16_t& p) { if (p >= t) ++p; }; for (Figure& f : h.figures) up(f.home); for (House& q : h.houses) up(q.seat); for (Past& e : h.events) up(e.place);
  OldPlace o; o.name = name; o.kind = SiteKind::Village; o.living = living; o.x = static_cast<int16_t>(x); o.y = static_cast<int16_t>(y); o.founded = static_cast<int16_t>(dateOf(now_).year); o.square = "the green"; h.places.insert(h.places.begin() + t, o);
  chronicled_.resize(ix(t), 0); chronicled_.push_back(0);
  Powers& p = *powers_; for (Power& f : p.list) f.hold.push_back(0); p.ruler.push_back(-1); p.pocket.push_back(-1); p.pocketed.push_back(-1); p.seen.push_back(0);
  wilds_->dread.push_back(10); magic_->temper.push_back(magic_->temper[ix(near)] * 0.5f); magic_->fear.push_back(0); magic_->seen.push_back(0); justice_->seen.push_back(0); customs_->heard.push_back(0); guilds_->found.push_back(0); war_->holds.resize(towns_.size() + 1); if (!vigil_->heard.empty()) vigil_->heard.resize(towns_.size() + 1, 0);

  const Town& b = town(near); TownConfig c; c.seed = w.dice; c.population = 90; c.aging = b.aging_; c.walkMetresPerMinute = b.pace_; c.kind = SiteKind::Village; c.living = living; c.name = name; c.index = t; c.inRegion = true; c.past = history_.get(); c.empty = true;
  towns_.push_back(std::make_unique<Town>(c)); Town& n = at(t); n.now_ = now_; n.weather_ = b.weather_; n.harvest_ = b.harvest_; for (int g = 0; g < kGoods; ++g) n.price_[g] = b.price_[g];
  n.powers_ = powers_.get(); n.wilds_ = wilds_.get(); n.depths_ = depths_.get(); n.magic_ = magic_.get(); n.life_ = life_.get(); n.sights_ = sights_.get(); n.craft_ = craft_.get(); n.strife_ = strife_.get(); n.justice_ = justice_.get(); n.customs_ = customs_.get(); n.guilds_ = guilds_.get(); n.kept_ = kept_.get(); n.war_ = war_.get(); n.near_ = near_.get(); n.vigil_ = vigil_.get(); n.omen_ = omen_.get(); n.view_.assign(p.list.size(), 0); n.homeCell_ = {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f}; n.founder_ = true; n.taxRate_ = kTax[1];
  std::vector<std::string> names; for (const Site& s : sites_) names.push_back(s.name);
  for (auto& q : towns_) q->siteNames_ = names;
  Landmark* own = nullptr; int best = 145; for (Landmark& m : sights_->list) if (m.town < 0) { const int d = (m.x - x) * (m.x - x) + (m.y - y) * (m.y - y); if (d < best) { best = d; own = &m; } }
  if (own) own->town = static_cast<int16_t>(t);  // every place has something it calls its own
  r.a = static_cast<int16_t>(t); roads_.push_back(r); h.roads.push_back("the " + name + " track");
  Colony k; k.town = static_cast<int16_t>(t); k.begun = day; k.plenty = plentyOf(groundAt(map_, x, y)); w.list.push_back(k); ++w.changes; return t;
}

// ---------------------------------------------------------------- who comes

int Region::journeysTo(int t) const { int k = 0; for (const Journey& j : journeys_) k += j.errand == Errand::Moving && j.to == t; return k; }
int Region::underCanvas(int t) const { int k = journeysTo(t); const Town& c = town(t); for (const Household& h : c.households_) if (!h.members.empty() && !h.guest && h.home < 0 && !(h.members.size() == 1 && c.P(h.members[0]).player)) ++k; return k; }

// Whether a household could go at all, and how much it would like to: about 0 for people with nothing against it.
float Region::wander(int from, Id household, std::string* why) const {
  const Town& a = town(from); const Household& h = a.households_[ix(household)]; float s = 0, grown = 0; std::string no;  // what they have here, and what they would leave
  const float room = (h.home < 0 ? 14.0f : 0.0f) + (h.coin < 60 ? 8.0f : 0.0f);
  float worst = 0; const auto against = [&](float v, const std::string& t) { s -= v; if (v > worst) { worst = v; no = t; } };
  for (Id m : h.members) {
    const Person& p = a.P(m); if (p.player || !canGo(from, p)) { if (why) *why = p.player ? "" : p.given + (p.pregnantUntil > 0 ? " is expecting, and it is no time to be sleeping under canvas." : " can't travel just now."); return -1e6f; }
    const int age = a.age(p); if (age < 18) { against(3, "It's no place for the little ones yet."); continue; }
    ++grown; s += p.trait[Openness] * 14 + p.trait[Courage] * 7 + (p.dream == Dream::SeeWorld || p.dream == Dream::OwnBusiness ? 12.0f : p.dream == Dream::QuietLife ? -6.0f : 0.0f) - p.mood * 0.12f;
    if (p.id == a.mayor_) against(60, "They look to me here. I can't walk away from that.");
    else if (p.business >= 0 && a.B(p.business).owner == p.id) against(30, "I have a business to run. I'd be leaving everything I built.");
    else if (p.business >= 0) against(5, "I have steady work here.");
    else s += 12;
    if (age > 55) against(static_cast<float>(age - 55) * 1.6f, "I'm too old to start again with a spade.");
    int kin = 0; std::string who; for (const Rel& r : p.rels) { const Person& q = a.P(r.other); if (q.alive && q.inTown && !q.player && q.household != household && a.related(p, q)) { ++kin; who = q.given; } } if (kin) against(static_cast<float>(std::min(3, kin)) * 4, "I couldn't leave " + who + ".");
  }
  if (grown < 1) return -1e6f;
  if (why) *why = no;
  return s / grown + room;
}

DeedResult Region::invite(int colony, Id who) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0 || colony < 0 || colony >= static_cast<int>(realm_->list.size())) return {false, "There is nobody here to ask."};
  Colony& w = realm_->list[ix(colony)]; Town& a = at(player_); if (w.town == player_) return {false, "They live here already."}; if (who < 0 || who >= static_cast<Id>(a.people_.size())) return {false, "There is nobody to ask."};
  const Person& p = a.P(who); if (!a.resident(p) || a.age(p) < 18) return {false, a.resident(p) ? "Ask " + p.given + "'s family." : "They can't answer for that."};
  if (p.household == a.P(a.player_).household) return {false, p.given + " goes where you live. Take your family with you when you go."};
  if (a.asleep(p)) return {false, p.given + " is asleep."};
  const int day = a.today(); for (const Asked& q : w.asked) if (q.soul == p.soul && day - q.day < 14) return {false, "You asked " + p.given + " not long ago. Give it time."};
  if (minutesBetween(player_, w.town) < 0) return {false, "There is no open road to " + sites_[ix(w.town)].name + "."};
  for (Id i : a.leaving_) if (i == p.household) return {false, p.given + " is already packing."};
  std::string no; float s = wander(player_, p.household, &no); a.approach(who); sync(); const Town& c = town(w.town); const std::string name = c.name_;
  const Household& h = a.houseOf(a.P(who)); float like = 0; int grown = 0; for (Id m : h.members) if (a.age(a.P(m)) >= 18) { const Rel* r = a.findRel(m, a.player_); ++grown; if (r) like += r->affection * 0.55f + r->trust * 0.2f + r->respect * 0.2f; } like /= static_cast<float>(std::max(1, grown));
  int homes = 0; for (const Place& q : c.places_) homes += q.kind == K::House && q.usable() && q.household < 0 && !q.yours;
  s += like + static_cast<float>(w.stage) * 6 - (w.tax == 2 ? 8.0f : w.tax == 0 ? -3.0f : 0.0f); const std::string given = a.P(who).given;
  if (homes <= journeysTo(w.town)) { s -= 7; if (no.empty()) no = "Ask me again when there's a roof."; } if (w.hungry > 3) { s -= 25; no = "I hear they're hungry there."; }
  if (no.empty() || like < 4) no = like < 4 ? "I hardly know you." : no;
  if (s < 14) { w.asked.erase(std::remove_if(w.asked.begin(), w.asked.end(), [&](const Asked& q) { return day - q.day >= 14; }), w.asked.end()); w.asked.push_back({a.P(who).soul, day}); return {false, "\"" + no + (s > 2 && like >= 4 ? " But I'll think about it" + std::string(".") : "") + "\""}; }
  const std::vector<Id> all = h.members; if (!send(Errand::Moving, player_, w.town, all, 0, {})) return {false, "There is no open road to " + name + "."};
  Rel& r = a.rel(who, a.player_); r.trust = clampf(r.trust + 5, -100, 100); return {true, given + " looks at you for a while. \"" + (like > 35 ? "I wondered when you'd ask." : "Why not? There's nothing much keeping me here.") + "\"" + (all.size() > 1 ? " By evening the whole family is on the road to " : " By evening they are on the road to ") + name + "."};
}

DeedResult Region::callSettlers(int colony) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0 || colony < 0 || colony >= static_cast<int>(realm_->list.size())) return {false, "There is nobody here to tell."}; Colony& w = realm_->list[ix(colony)]; if (w.town == player_ || colonyOf(player_) >= 0) return {false, "Tell people somewhere bigger."};
  Town& a = at(player_); Household& mine = a.houseOf(a.P(a.player_)); if (a.outcast()) return {false, "Nobody here will listen to you."}; if (mine.coin < 30) return {false, "It would take 30 coins to buy enough rounds."}; if (w.word > 85) return {false, "Everybody is talking about it already."};
  const float more = town(player_).kind_ == SiteKind::City ? 40.0f : town(player_).kind_ == SiteKind::Town ? 28.0f : 15.0f; mine.coin -= 30; a.treasury_ += 30; w.word = clampf(w.word + more, 0, 100); advance(120); return {true, "You stand on a bench and tell them about " + sites_[ix(w.town)].name + ". You leave out the mud. Some laugh. Some ask how far it is."};
}

// Walks there with whoever shares the player's household, so that nobody has to be left behind.
DeedResult Region::bringFamily(int colony) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0 || colony < 0 || colony >= static_cast<int>(realm_->list.size()) || realm_->list[ix(colony)].town == player_) return {false, "You can't set out from here."};
  const int from = player_, to = realm_->list[ix(colony)].town; Town& a = at(from); const Id me = a.player_; if (a.houseOf(a.P(me)).members.size() < 2) return {false, "Nobody here lives with you."};
  if (wilds_->facing >= 0) return {false, facingText()};
  if (minutesBetween(from, to) < 0) return {false, "There is no open road to " + sites_[ix(to)].name + "."};
  std::vector<Id> all; for (Id i : a.houseOf(a.P(me)).members) if (i != me) { const Person& p = a.P(i); if (!p.alive || !p.inTown || p.away || p.jailUntilDay > a.today() || p.illness > 0.4f || p.injury > 0.5f) return {false, p.given + " can't travel just now."}; all.push_back(i); }
  if (a.placed_) return movedIn(from, to, all, walkTo(to));
  const DeedResult r = walkTo(to); return movedIn(from, to, all, r);
}
DeedResult Region::movedIn(int from, int to, const std::vector<Id>& all, const DeedResult& walked) {
  if (!walked.ok) return walked;
  Town &a = at(from), &b = at(to); const Id me = a.player_; const Id love = a.P(me).partner; const Bond bond = a.P(me).bond; const int32_t since = a.P(me).bondDay; const bool mine = love >= 0 && std::find(all.begin(), all.end(), love) != all.end();
  if (mine) { a.P(love).partner = a.P(me).partner = None; a.P(love).bond = a.P(me).bond = Bond::None; }  // nobody is being left, so nobody grieves
  const Id hh = a.newHousehold(None, 0); for (Id i : all) a.joinHousehold(i, hh);
  { Household& old = a.houseOf(a.P(me)); Household& go = a.households_[ix(hh)]; go.coin += old.coin; old.coin = 0; for (int g = 0; g < kGoods; ++g) { go.pantry[g] += old.pantry[g]; old.pantry[g] = 0; } }
  std::vector<int32_t> souls; for (Id i : all) souls.push_back(a.P(i).soul);
  migrate(from, hh, to); const Id you = b.player_; Person& q = b.P(you); const Id with = b.localOf(souls[0]);
  if (b.houseOf(q).home >= 0) for (int32_t s : souls) b.joinHousehold(b.localOf(s), q.household); else b.joinHousehold(you, b.P(with).household);
  if (b.houseOf(q).home >= 0) b.hearth_.bought = true;
  if (mine) { Person& l = b.P(b.localOf(souls[ix(static_cast<int>(std::find(all.begin(), all.end(), love) - all.begin()))])); l.partner = you; q.partner = l.id; l.bond = q.bond = bond; l.bondDay = q.bondDay = since; }
  for (int32_t s : souls) { const Id i = b.localOf(s); const Person& c = b.P(i); if ((c.mother == you || c.father == you) && std::find(q.children.begin(), q.children.end(), i) == q.children.end()) q.children.push_back(i); for (int k = 0; k < 2; ++k) { Rel& r = k ? b.rel(i, you) : b.rel(you, i); r.affection = std::max(r.affection, 45.0f); r.trust = std::max(r.trust, 40.0f); r.familiarity = std::max(r.familiarity, 90.0f); } }
  return {true, walked.text + (b.houseOf(q).home >= 0 ? " Your family puts their things down in a house of your own." : " Your family looks at the canvas, and then at you, and then starts unpacking.")};
}

// One try at finding a household that would go of its own accord. True when one sets out.
bool Region::drift(Colony& w) {
  Rng dice; dice.s = w.town * 2654435761ULL ^ realm_->dice; const int src = dice.below(size()); const uint32_t pick = static_cast<uint32_t>(dice.below(1 << 20)); const float luck = dice.range(-12, 12); realm_->dice = dice.s;
  if (src == w.town || colonyOf(src) >= 0 || town(src).households_.empty() || minutesBetween(src, w.town) < 0) return false;
  const Town& a = town(src); const Id h = static_cast<Id>(pick % a.households_.size()); const Household& q = a.households_[ix(h)]; if (q.members.empty() || q.guest) return false;
  for (Id i : a.leaving_) if (i == h) return false;
  float like = 0; if (a.player_ >= 0) for (Id m : q.members) if (const Rel* r = a.findRel(m, a.player_)) like += r->affection * 0.3f;
  if (wander(src, h, nullptr) + like + luck < 14.0f + (w.tax == 2 ? 6.0f : 0.0f)) return false;
  const std::vector<Id> all = q.members; const std::string who = a.fullName(all[0]) + (all.size() > 1 ? " and family" : "");
  if (!send(Errand::Moving, src, w.town, all, 0, {})) return false;
  diaryOf(w, who + " set out from " + a.name_ + "."); return true;
}
void Region::diaryOf(Colony& w, const std::string& line) { w.diary.push_back(line); if (w.diary.size() > 40) w.diary.erase(w.diary.begin()); }

// ---------------------------------------------------------------- what goes up

float Region::raiseHours(const Colony& w, Id place) const { const Place& p = town(w.town).L(place); return std::ceil(static_cast<float>(p.tw * p.th) * (p.kind == K::House ? 5.0f : 6.0f)); }
float Region::raiseCost(const Colony& w, Id place) const {
  const Place& p = town(w.town).L(place); const Site& s = sites_[ix(w.town)]; const int trees = of(groundAt(map_, s.x, s.y), Land::Forest); return std::round(static_cast<float>(p.tw * p.th) * (p.kind == K::House ? 3.0f : 6.0f) * (trees > 14 ? 0.6f : trees > 3 ? 1.0f : 1.4f));
}
std::vector<Id> Region::couldRaise(int colony) const {  // one of each kind
  std::vector<Id> l; const Town& c = town(realm_->list[ix(colony)].town); bool had[static_cast<int>(K::Count)] = {};
  for (const Place& p : c.places_) if (!p.built && !p.outdoor && !p.yours && !had[static_cast<int>(p.kind)]) { had[static_cast<int>(p.kind)] = true; l.push_back(p.id); }
  return l;
}
void Region::chooseNext(Colony& w) {
  Town& c = at(w.town); int pop = 0, homes = 0; for (const Person& p : c.people_) pop += c.resident(p); for (const Place& p : c.places_) homes += p.kind == K::House && p.usable() && p.household < 0 && !p.yours;
  const auto free = [&](K k, int nth) { int up = 0; Id next = None; for (const Place& p : c.places_) if (p.kind == k) { if (p.built) ++up; else if (next < 0 && !p.yours) next = p.id; } return up < nth ? next : static_cast<Id>(None); };
  Id next = None; const K trade = tradeOf(c.living_); struct Step { K k; int nth, pop; }; const Step steps[] = {{K::Farm, 1, 5}, {trade, 1, 9}, {K::Store, 1, 13}, {K::Tavern, 1, 17}, {K::Mill, 1, 20}, {K::Bakery, 1, 21}, {K::Smithy, 1, 26}, {K::Temple, 1, 31}, {trade, 2, 36}, {K::Builder, 1, 40}, {trade, 3, 50}};
  const int canvas = underCanvas(w.town); if (homes < 1 || canvas > homes) next = free(K::House, 999);
  if (pop >= 6 && free(K::Farm, 1) >= 0) next = free(K::Farm, 1);
  if (next < 0) for (const Step& s : steps) if (pop + (c.treasury_ > 800 ? 4 : 0) >= s.pop)  // a full chest can look ahead
     { next = free(s.k, s.nth); if (next >= 0) break; }
  if (next < 0 && homes < 2) next = free(K::House, 999);
  w.project = next; w.done = 0; w.chosen = false; w.hours = next >= 0 ? raiseHours(w, next) : 0; c.raising_ = next; c.laid_ = 0;
}
DeedResult Region::raiseNext(Id place) {
  sync(); const int i = player_ < 0 || outside_ ? -1 : colonyOf(player_); if (i < 0) return {false, "You have started nothing here."}; Colony& w = realm_->list[ix(i)]; if (!w.led) return {false, "They don't ask you any more."}; Town& c = at(player_);
  if (place < 0 || place >= static_cast<Id>(c.places_.size()) || c.L(place).built || c.L(place).outdoor || c.L(place).yours) return {false, "There is nothing to raise there."};
  if (place == w.project) return {false, "They are at it already."};
  const float keep = w.done; const bool same = w.project >= 0;
  w.project = place; w.done = std::min(keep * 0.7f, raiseHours(w, place) * 0.5f); w.hours = raiseHours(w, place); w.chosen = true; c.raising_ = place; c.laid_ = 0; return {true, std::string("You pace out the ") + kindName(c.L(place).kind) + (same && keep > 1 ? ". Some grumble, and carry the timber across." : ", and they watch you do it.")};
}
DeedResult Region::lendHand() {
  sync(); const int i = player_ < 0 || outside_ || depths_->inside >= 0 ? -1 : colonyOf(player_); if (i < 0 || realm_->list[ix(i)].project < 0) return {false, "Nothing is being built here."}; if (wilds_->facing >= 0) return {false, facingText()};
  Town& c = at(player_); const Id place = realm_->list[ix(i)].project; { Colony& w = realm_->list[ix(i)]; const int m = static_cast<int>(now_ % kDay); if (c.P(c.player_).injury > 0.5f) return {false, "You are too badly hurt to lift anything."}; if (m < hm(5) || m > hm(20)) return {false, "It is too dark to see the line."}; if (w.shiftDay != c.today()) { w.shiftDay = c.today(); w.shifts = 0; } if (w.shifts >= 2) return {false, "You have done a full day already."}; ++w.shifts; }
  if (c.placed_) c.placePlayer(place); else c.goTo(place); sync(); advance(240);
  Person& me = c.P(c.player_); float& skill = me.skill[static_cast<int>(K::Builder)]; c.laid_ += 4 * (0.8f + skill * 0.006f); skill = std::min(100.0f, skill + 1.2f * (1 - skill / 105)); int saw = 0;
  for (const Person& q : c.people_) if (q.act.kind == Act::Build && c.present(q, place)) { ++saw; Rel& r = c.rel(q.id, c.player_); r.respect = clampf(r.respect + 2, -100, 100); r.affection = clampf(r.affection + 1.2f, -100, 100); r.familiarity = clampf(r.familiarity + 4, 0, 100); }
  const std::string what = kindName(c.L(place).kind); raiseOn(realm_->list[ix(i)]); return {true, c.L(place).built ? "The last peg goes in, and the " + what + " stands." : saw ? "You work four hours beside " + std::string(saw == 1 ? "one of them" : std::to_string(saw) + " of them") + ". Nobody calls you anything but your name." : "You work four hours on the " + what + " by yourself."};
}

// Takes in whatever has been done since last time, and opens the doors when it is enough.
void Region::raiseOn(Colony& w) {
  Town& c = at(w.town); if (w.project < 0) { c.laid_ = 0; return; }
  if (w.done <= 0 && c.laid_ > 0) { const float cost = raiseCost(w, w.project), paid = clampf(c.treasury_ - 20, 0, cost); c.treasury_ -= paid; w.hours += (cost - paid) * 0.6f; }  // what can't be bought is cut and carried
  w.done += c.laid_; c.laid_ = 0; if (w.done + 0.01f < w.hours) return;
  const Id place = w.project; Place& p = c.L(place); p.built = true; p.damage = p.fire = 0; ++realm_->changes; w.word = clampf(w.word + (p.kind == K::House ? 1.5f : 7.0f), 0, 100); w.project = c.raising_ = None;
  if (p.kind == K::House) { const int32_t e = c.happen(Ev::HouseBuilt, None, None, place, 0, 1); c.witness(e, place); for (Household& h : c.households_) if (!h.members.empty() && !h.guest && h.home < 0) { c.rehome(h); if (h.home >= 0 && c.player_ >= 0 && c.P(c.player_).household == h.id) c.hearth_.bought = true; }  // nobody asks the founder for rent
    diaryOf(w, p.household >= 0 ? "A house is finished, and " + c.fullName(c.households_[ix(p.household)].members[0]) + " sleeps under a roof." : "A house is finished, and stands empty for whoever comes next."); }
  else {
    const Id own = c.openBusiness(place); const int32_t e = c.happen(Ev::Opened, own, None, place, 1, 2); if (own >= 0) c.noteLife(own, e); c.witness(e, place);
    diaryOf(w, (own >= 0 ? c.fullName(own) + " opened " : std::string("There is now ")) + (own >= 0 ? "the " : "a ") + kindName(p.kind) + ".");
  }
  for (Person& q : c.people_) if (c.resident(q)) q.joy = clampf(q.joy + 8, 0, 100);
  chooseNext(w);
}

// ---------------------------------------------------------------- how it is run

DeedResult Region::setLaw(int colony, int tax, bool open, bool pot) {
  if (colony < 0 || colony >= static_cast<int>(realm_->list.size())) return {false, "You have started nothing."};
  Colony& w = realm_->list[ix(colony)]; if (!w.led) return {false, "They don't ask you any more."}; if (w.town != player_ || outside_) return {false, "Go there and tell them yourself."};
  tax = clampi(tax, 0, 2); const bool harder = tax > w.tax, shut = w.open && !open, mean = w.pot && !pot; w.tax = static_cast<uint8_t>(tax); w.open = open; w.pot = pot; Town& c = at(w.town); c.taxRate_ = kTax[tax]; c.pot_ = pot;
  return {true, harder ? "They hear you out. Nobody says anything until you have gone." : mean ? "\"Everyone feeds their own, then,\" somebody says." : shut ? "From now on, people have to be asked." : "They seem glad of it."};
}
DeedResult Region::chest(int amount) {
  sync(); const int i = player_ < 0 || outside_ || depths_->inside >= 0 ? -1 : colonyOf(player_); if (i < 0) return {false, "You have started nothing here."}; Colony& w = realm_->list[ix(i)]; Town& c = at(player_); Household& mine = c.houseOf(c.P(c.player_)); const float v = static_cast<float>(clampi(amount, -100000, 100000));
  if (v > 0) { if (mine.coin < v) return {false, "You don't have that much."}; mine.coin -= v; c.treasury_ += v; return {true, "You put " + coinText(v) + " in the common chest."}; }
  if (!w.led) return {false, "They have put a lock on it."};
  if (c.treasury_ < -v || v >= 0) return {false, "There isn't that much in it."};
  c.treasury_ += v; mine.coin -= v;
  for (const Person& p : c.people_) if (c.resident(p) && c.age(p) >= 16) { Rel& r = c.rel(p.id, c.player_); r.trust = clampf(r.trust + v * (w.hungry ? 0.10f : 0.03f), -100, 100); r.affection = clampf(r.affection + v * (w.hungry ? 0.08f : 0.015f), -100, 100); }
  return {true, "You take " + coinText(-v) + " out of the common chest. It is a small place, and they can count."};
}
float Region::regardIn(const Colony& w) const {  // what the grown people there think of whoever started it
  const Town& c = town(w.town); float s = 0; int n = 0; if (c.player_ < 0) return 0; for (const Person& p : c.people_) if (c.resident(p) && c.age(p) >= 16) { ++n; if (const Rel* r = c.findRel(p.id, c.player_)) s += r->affection * 0.6f + r->respect * 0.2f + r->trust * 0.2f; } return n ? s / static_cast<float>(n) : 0;
}

void Region::provide(Colony& w) {
  Town& c = at(w.town); const Date d = dateOf(now_); const float season[4] = {0.9f, 1.2f, 1.3f, 0.45f}; float wild = w.plenty * season[static_cast<int>(d.season)]; bool short_ = false; std::vector<std::pair<float, Id>> need;
  for (const Household& h : c.households_) { if (h.members.empty() || h.guest) continue; const float days = c.rations(h) / static_cast<float>(h.members.size()); if (days < 2) need.push_back({days, h.id}); }
  std::sort(need.begin(), need.end()); const Site& s = sites_[ix(w.town)]; const Around g = groundAt(map_, s.x, s.y); const bool water = g.sea2 + g.river2 > 0;
  for (const auto& [days, id] : need) {
    Household& h = c.households_[ix(id)]; const float n = static_cast<float>(h.members.size()); float want = std::min(1.6f, 2.2f - days) * n; const auto give = [&](Good k, float r) { h.pantry[static_cast<int>(k)] += r / goodInfo(k).ration; };
    const float took = std::min(want, wild); wild -= took; want -= took; if (took > 0) { give(water ? Good::Fish : Good::Meat, took * 0.5f); give(Good::Vegetables, took * 0.5f); }
    if (want > 0.05f && w.pot) { const float buy = std::min(want, std::max(0.0f, c.treasury_ - 10) / 1.3f); c.treasury_ -= buy * 1.3f; at(0).treasury_ += buy * 1.3f; give(Good::Bread, buy); want -= buy; }
    if (days < 0.6f && want > n * 0.8f) short_ = true;
  }
  w.hungry = short_ ? w.hungry + 1 : 0; if (w.hungry == 3) diaryOf(w, "There is not enough to eat, and people have started saying so.");
}

void Region::settlements() {
  const int day = static_cast<int>(now_ / kDay), hour = static_cast<int>(now_ % kDay) / 60; const Date d = dateOf(now_);
  for (size_t i = 0; i < realm_->list.size(); ++i) {
    Colony& w = realm_->list[i]; Town& c = at(w.town);
    if (hour == 6) { provide(w); if (w.led) c.taxRate_ = kTax[w.tax]; w.word = clampf(w.word * 0.98f - 0.1f, 0, 100); }
    if (hour == 9) {  // what the chest can spare brings in carpenters from the nearest town
      w.hired = w.project >= 0 && d.weekday != kRestDay ? std::floor(clampf((c.treasury_ - 150) * 0.2f, 0, 96)) : 0; c.treasury_ -= w.hired; at(0).treasury_ += w.hired; c.laid_ += w.hired / 4;
    }
    if (hour == 9 || hour == 18) { raiseOn(w); if (w.project < 0) chooseNext(w); }
    if (hour != 8) continue;
    int pop = 0; for (const Person& p : c.people_) pop += (c.resident(p) || (p.away && p.alive && p.livesIn == w.town)); 
    if (w.led ? w.open : true) {
      Rng dice; dice.s = realm_->dice; int homes = 0; for (const Place& p : c.places_) homes += p.kind == K::House && p.usable() && p.household < 0 && !p.yours; const int canvas = underCanvas(w.town);
      const bool go = canvas < homes + 3 && pop < 105 && w.hungry < 2 && dice.chance((0.08f + w.word * 0.0022f) * (homes > canvas ? 1.4f : 0.8f)); const bool far = dice.chance(0.25f); realm_->dice = dice.s;
      if (go) { if (far) { c.immigrate(1); diaryOf(w, "Somebody came in off the road from beyond the region, and stayed."); } else for (int k = 0; k < 30; ++k) if (drift(w)) break; }
    }
    const uint8_t stage = pop >= 40 ? 2 : pop >= 12 ? 1 : 0;
    if (stage > w.stage) {
      w.stage = stage; ++realm_->changes; w.word = clampf(w.word + 25, 0, 100); const int32_t e = c.happen(Ev::Grew, c.player_, None, c.findPlace(K::Square, None), static_cast<float>(stage), 3); if (c.player_ >= 0) c.noteLife(c.player_, e); c.witness(e, c.findPlace(K::Square, None)); diaryOf(w, "It is not a " + std::string(colonyStage(stage - 1)) + " any more. People have started calling it a " + colonyStage(stage) + ".");
      if (stage == 2) { const Site s = sites_[ix(w.town)]; Road r; const int to = trackTo(s.x, s.y, w.town, r); if (to >= 0) { r.a = w.town; roads_.push_back(r); history_->roads.push_back("the " + sites_[ix(to)].name + " way"); diaryOf(w, "Enough people have walked to " + sites_[ix(to)].name + " that there is a road."); } }
    }
    if (d.weekday != 4 || c.player_ < 0) continue;
    for (const Person& p : c.people_) if (c.resident(p) && c.age(p) >= 16) { Rel& r = c.rel(p.id, c.player_); r.affection = clampf(r.affection + (w.tax == 0 ? 0.4f : w.tax == 1 ? 0.0f : -2.0f) + (p.food < 45 ? -2.0f : 0.2f) + (p.homelessDays > 25 ? -1.2f : 0.2f), -100, 100); r.familiarity = clampf(r.familiarity + 2, 0, 100); }
    const float think = regardIn(w); if (!w.led || pop < 15) continue;
    if (think < -18) {  // they were free to come, and they are free to choose
      w.led = false; c.founder_ = false; c.pot_ = true; c.election(); ++realm_->changes; const Id who = c.mayor_; diaryOf(w, who >= 0 ? "They met on the green without you, and chose " + c.fullName(who) + " to speak for them." : "They met on the green without you, and decided they need nobody.");
    } else if (think < -10) diaryOf(w, "People stop talking when you come near.");
  }
  (void)day;
}

bool Region::realmSound() const {
  const Realm& w = *realm_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; if (w.list.size() > 100) return false; std::vector<bool> had(ix(size()), false);
  for (const Colony& c : w.list) {
    if (c.town < 0 || c.town >= size() || had[ix(c.town)] || c.stage > 2 || c.tax > 2 || !ok(c.word, 0, 100) || !ok(c.plenty, 0, 100) || !ok(c.hours, 0, 1e5f) || !ok(c.hired, 0, 1000) || !ok(c.done, 0, 1e5f) || c.hungry < 0 || c.asked.size() > 5000 || c.diary.size() > 200) return false;
    had[ix(c.town)] = true;
    if (c.project < -1 || c.project >= static_cast<Id>(town(c.town).places_.size()) || (c.project >= 0 && (town(c.town).L(c.project).outdoor || town(c.town).L(c.project).built || town(c.town).L(c.project).business >= 0))) return false;
  }
  for (const auto& t : towns_) if (t->raising_ < -1 || t->raising_ >= static_cast<Id>(t->places_.size()) || !ok(t->laid_, 0, 1e6f)) return false;
  return true;
}

}  // namespace hz
