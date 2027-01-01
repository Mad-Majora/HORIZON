// Raising a house. What it is made of decides how long it takes, how it burns and how good it is to come home to,
// and the people who like you will turn up with their sleeves rolled without being asked.
#include "horizon/region.h"
#include <algorithm>
#include <cmath>

namespace hz {
namespace {
using S = Stuff; using C = Chamber;
size_t ix(int i) { return static_cast<size_t>(i); }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
constexpr float kWage = 9; constexpr int kMostHands = 6;
bool timber(S s) { return s == S::Oak || s == S::Pine || s == S::Yew; }
// What will stand up, and what will keep the rain out, is a matter of what it is like.
bool standsUp(S s) { const Matter& m = matterOf(s); return s == S::Clay || (m.hard >= 0.28f && m.tough >= 0.15f && m.metal <= 0 && s != S::Antler && s != S::OldAmber && s != S::SilverOre) || s == S::Chalk; }
bool shedsRain(S s) { return s == S::Reed || s == S::Clay || s == S::Hide || s == S::Feather || timber(s) || s == S::Stone || s == S::GreatBone; }
float slow(S s) { const Matter& m = matterOf(s); return s == S::Clay ? 1.05f : 0.6f + m.hard * 0.95f; }
float catches(S s) { const float b = matterOf(s).burn; return s == S::Clay ? 0.0f : b; }
struct Span { float need[3]; float hours[3]; };
Span spanOf(const Place& p, const Plan& a) {
  const float area = static_cast<float>(p.tw * p.th), floors = a.upper.empty() ? 1.0f : 1.7f, rooms = 1 + static_cast<float>(a.ground.size() + a.upper.size()); Span s{};
  s.need[0] = std::ceil(area * 1.2f * floors + (a.cellar ? area * 0.5f : 0.0f)); s.need[1] = std::ceil(area * 0.9f); s.need[2] = std::ceil(rooms * 3);
  s.hours[0] = std::ceil(area * 2.3f * floors * slow(a.walls) + (a.cellar ? area * 2.0f : 0.0f)); s.hours[1] = std::ceil(area * 1.5f * slow(a.roof)); s.hours[2] = std::ceil(rooms * 6); return s;
}
bool fitting(Need n, const Plan& a, S s) { return n == Need::Walls ? s == a.walls : n == Need::Roof ? s == a.roof : timber(s); }
const char* sellerOf(S s) { switch (s) { case S::Oak: case S::Pine: case S::Yew: return "the woodcutters"; case S::Reed: return "the reed beds"; case S::Clay: return "the clay pits"; case S::Hide: return "the butcher"; default: return "the quarry"; } }
}  // namespace

const char* chamberName(Chamber c) { static const char* const n[] = {"bedroom", "kitchen", "storeroom", "workshop", "forge", "weaving room", "study", "guest room"}; return n[static_cast<int>(c)]; }

int Region::roomsAcross(Id place) const { if (player_ < 0 || place < 0 || place >= static_cast<Id>(town(player_).places().size())) return 0; const Place& p = town(player_).L(place); const bool ns = p.facing == 0 || p.facing == 2; return clampi(static_cast<int>(static_cast<float>(ns ? p.tw : p.th) * kTile / 2.6f), 1, 4); }
int Region::houseAt(int t, Id place) const { const std::vector<Dwelling>& l = homestead_->houses; for (size_t i = 0; i < l.size(); ++i) if (l[i].town == t && l[i].place == place) return static_cast<int>(i); return -1; }
float Region::plotPrice(Id place) const { return std::round(town(player_).homePrice(place) * (town(player_).kind_ == SiteKind::Village ? 0.16f : 0.22f)); }

std::string Region::whyNoPlot(Id place) const {
  if (player_ < 0 || outside_ || depths_->inside >= 0) return "You are not in a town.";
  const Town& c = town(player_); if (place < 0 || place >= static_cast<Id>(c.places().size())) return "There is nothing there."; const Place& p = c.L(place);
  if (p.kind != PlaceKind::House || p.built) return "There is a house there already.";
  if (p.yours) return "It is already yours.";
  if (c.outcast()) return "Nobody here will sell to you.";
  for (const Dwelling& h : homestead_->houses) if (!h.done) return "Finish the house you have begun first.";
  if (homestead_->houses.size() >= 40) return "You have houses enough.";
  const float cost = plotPrice(place); return c.houseOf(c.P(c.player_)).coin < cost ? "It costs " + coinText(cost) + "." : "";
}
DeedResult Region::buyPlot(Id place) {
  sync(); if (const std::string no = whyNoPlot(place); !no.empty()) return {false, no}; Town& c = at(player_); const float cost = plotPrice(place); c.houseOf(c.P(c.player_)).coin -= cost; c.treasury_ += cost; Place& p = c.L(place); p.yours = true;
  Dwelling h; h.town = static_cast<int16_t>(player_); h.place = place; h.begun = c.today(); if (roomsAcross(place) < 2) h.plan.ground.resize(1); homestead_->houses.push_back(h); return {true, "You pace it out from one corner to the other. It is mud and nettles, and it is yours. Decide what will stand on it."};
}

std::string Region::whyNotPlan(Id place, const Plan& a) const {
  if (player_ < 0) return "";
  const int i = houseAt(player_, place); if (i < 0) return "You don't own that."; const Dwelling& h = homestead_->houses[ix(i)]; if (h.done) return "It is finished. You can still change what the rooms are for."; if (h.work > 0) return "The walls have been begun. It is too late to change your mind about the shape.";
  const int most = roomsAcross(place); if (static_cast<int>(a.ground.size()) > most || static_cast<int>(a.upper.size()) > most) return "The plot is only wide enough for " + std::to_string(most) + (most == 1 ? " room" : " rooms") + " side by side."; if (a.ground.empty() && a.upper.empty()) return "It needs somewhere to sleep.";
  bool bed = false; for (C c : a.ground) { if (c >= C::Count) return "What is that room for?"; bed = bed || c == C::Bedroom; } for (C c : a.upper) { if (c >= C::Count) return "What is that room for?"; bed = bed || c == C::Bedroom; if (c == C::Forge) return "Nobody puts a forge upstairs twice."; } if (!bed) return "It needs somewhere to sleep.";
  if (a.walls >= S::Count || !standsUp(a.walls)) return "Walls won't stand up made of that.";
  if (a.roof >= S::Count || !shedsRain(a.roof)) return "That won't keep the rain out.";
  for (int k = 0; k < 2; ++k) if (h.have[k] > 0 && (k == 0 ? h.plan.walls != a.walls : h.plan.roof != a.roof)) return "You have already brought " + std::string(stuffName(k == 0 ? h.plan.walls : h.plan.roof)) + " for it.";
  return "";
}
DeedResult Region::planHouse(Id place, const Plan& a) { sync(); if (const std::string no = whyNotPlan(place, a); !no.empty()) return {false, no}; Dwelling& h = homestead_->houses[ix(houseAt(player_, place))]; h.plan = a; return {true, "You peg it out with string, and stand in the middle of the main room, and look out of a window that isn't there yet."}; }

float Region::houseNeeds(int house, Need n) const { const Dwelling& h = homestead_->houses[ix(house)]; return spanOf(town(h.town).L(h.place), h.plan).need[static_cast<int>(n)]; }
float Region::houseHours(int house) const { const Dwelling& h = homestead_->houses[ix(house)]; const Span s = spanOf(town(h.town).L(h.place), h.plan); return s.hours[0] + s.hours[1] + s.hours[2]; }
Need Region::houseStage(int house) const { const Dwelling& h = homestead_->houses[ix(house)]; if (h.done) return Need::Count; const Span s = spanOf(town(h.town).L(h.place), h.plan); return h.work < s.hours[0] ? Need::Walls : h.work < s.hours[0] + s.hours[1] ? Need::Roof : Need::Inside; }
std::vector<Stuff> Region::buildingStuff(Need n) { std::vector<S> l; for (int i = 0; i < kStuffs; ++i) { const S s = static_cast<S>(i); if (n == Need::Walls ? standsUp(s) : n == Need::Roof ? shedsRain(s) : timber(s)) l.push_back(s); } return l; }
float Region::houseBurns(const Plan& a) { return 0.35f + 0.7f * catches(a.walls) + 0.65f * catches(a.roof); }

DeedResult Region::bringStuff(Id place, Need n) {
  sync(); const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || n >= Need::Count) return {false, "You are building nothing here."}; Dwelling& h = homestead_->houses[ix(i)]; if (h.done) return {false, "It is finished."}; if (outside_ || depths_->inside >= 0) return {false, "You are not in " + town(player_).name() + "."};
  const int k = static_cast<int>(n); float gap = houseNeeds(i, n) - h.have[k]; if (gap <= 0) return {false, "There is enough of that already."}; int took = 0; std::string what; Craft& w = *craft_;
  for (size_t q = 0; q < w.things.size() && gap > 0;) { Thing& t = w.things[q]; if (t.form != Form::Raw || t.parts[0].share < 0.9f || t.burnt > 0.3f || !fitting(n, h.plan, t.parts[0].stuff)) { ++q; continue; } const int use = std::min(t.count, static_cast<int>(std::ceil(gap / std::max(0.1f, t.size)))); gap -= static_cast<float>(use) * t.size; h.have[k] += static_cast<float>(use) * t.size; took += use; what = stuffName(t.parts[0].stuff); t.count -= use; if (t.count <= 0) w.things.erase(w.things.begin() + static_cast<std::ptrdiff_t>(q)); else ++q; }
  if (took == 0) return {false, std::string("You are carrying nothing that will do. It wants ") + (n == Need::Walls ? stuffName(h.plan.walls) : n == Need::Roof ? stuffName(h.plan.roof) : "oak, pine or yew") + "."};
  h.have[k] = std::min(h.have[k], 10000.0f); return {true, "You stack " + std::to_string(took) + " " + what + " on the plot" + (gap > 0 ? ". It needs " + std::to_string(static_cast<int>(std::ceil(gap))) + " more." : ". That is enough.")};
}
float Region::haulPrice(int house, Need n) const {
  const Dwelling& h = homestead_->houses[ix(house)]; const S s = n == Need::Walls ? h.plan.walls : n == Need::Roof ? h.plan.roof : S::Pine; if (rareStuff(s)) return 0; const float gap = houseNeeds(house, n) - h.have[static_cast<int>(n)]; if (gap <= 0) return 0; const Town& c = town(h.town); const float market = timber(s) ? c.price(Good::Wood) / goodInfo(Good::Wood).base : 1.0f; return std::ceil(gap * (0.9f + matterOf(s).worth * 1.1f * market));
}
DeedResult Region::haulStuff(Id place, Need n) {
  sync(); const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || n >= Need::Count) return {false, "You are building nothing here."}; Dwelling& h = homestead_->houses[ix(i)]; if (h.done) return {false, "It is finished."}; if (outside_ || depths_->inside >= 0) return {false, "You are not in " + town(player_).name() + "."}; const S s = n == Need::Walls ? h.plan.walls : n == Need::Roof ? h.plan.roof : S::Pine; const float cost = haulPrice(i, n);
  if (cost <= 0) return {false, rareStuff(s) ? "Nobody can sell you that. You will have to find it." : "There is enough of that already."};
  Town& c = at(player_); Household& mine = c.houseOf(c.P(c.player_)); if (mine.coin < cost) return {false, "It would cost " + coinText(cost) + "."}; mine.coin -= cost; Business* shop = nullptr; if (timber(s)) for (Business& b : c.businesses_) if (b.open && b.kind == PlaceKind::Woodcutter) shop = &b; if (shop) { shop->coin += cost; shop->soldToday += cost; } else c.treasury_ += cost;
  h.have[static_cast<int>(n)] = houseNeeds(i, n); return {true, std::string("A cart comes round from ") + sellerOf(s) + " and tips it all on the plot. That is " + coinText(cost) + "."};
}

std::string Region::whyNotBuild(Id place) const {
  if (player_ < 0) return "";
  const int i = houseAt(player_, place); if (i < 0) return "You are building nothing here."; const Dwelling& h = homestead_->houses[ix(i)]; if (h.done) return "It is finished."; if (outside_ || depths_->inside >= 0) return "You are not in " + town(player_).name() + "."; if (wilds_->facing >= 0) return facingText();
  const Need n = houseStage(i); const float gap = houseNeeds(i, n) - h.have[static_cast<int>(n)]; if (gap > 0.01f) return "You need " + std::to_string(static_cast<int>(std::ceil(gap))) + " more " + (n == Need::Walls ? std::string(stuffName(h.plan.walls)) + " for the walls." : n == Need::Roof ? std::string(stuffName(h.plan.roof)) + " for the roof." : std::string("timber for the floors and doors.")); if (town(player_).P(town(player_).player_).injury > 0.5f) return "You are too badly hurt to lift anything."; const int m = static_cast<int>(now_ % kDay); return m < hm(5) || m > hm(20) ? "It is too dark to see the line." : "";
}
DeedResult Region::buildShift(Id place) {
  sync(); if (const std::string no = whyNotBuild(place); !no.empty()) return {false, no}; const int i = houseAt(player_, place); Town& c = at(player_); { Dwelling& h = homestead_->houses[ix(i)]; if (h.shiftDay != c.today()) { h.shiftDay = c.today(); h.shifts = 0; } if (h.shifts >= 2) return {false, "You have done a full day already. Your hands won't close."}; ++h.shifts; }
  if (c.placed_) c.placePlayer(place); else c.goTo(place); sync(); if (houseStage(i) == Need::Count) return {false, "It is finished."}; const Need was = houseStage(i); advance(240); if (homestead_->houses[ix(i)].done) return {true, "By the time you put your tools down there is nothing left to do."};
  Person& me = c.P(c.player_); float& skill = me.skill[static_cast<int>(PlaceKind::Builder)]; const float hours = 4 * (0.8f + skill * 0.006f) * (c.weather().rain > 0.5f ? 0.8f : 1.0f); skill = std::min(100.0f, skill + 1.4f * (1 - skill / 105)); laid(i, hours, skill * 0.01f); std::string text = was == Need::Walls ? "You spend four hours on the walls, and they come up another course." : was == Need::Roof ? "You spend four hours on the roof, and see further than you ever have from this street." : "You spend four hours on floors and doors, and one of the doors shuts.";
  if (homestead_->houses[ix(i)].done) text += " " + homestead_->houses[ix(i)].diary.back();
  watchPlayer(); return {true, text};
}
DeedResult Region::hireHands(Id place, int n) {
  sync(); const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || homestead_->houses[ix(i)].done) return {false, "You are building nothing here."}; n = clampi(n, 0, kMostHands); Dwelling& h = homestead_->houses[ix(i)]; h.hands = static_cast<int16_t>(n); return {true, n == 0 ? "You tell them you will manage." : (n == 1 ? std::string("One of them") : std::to_string(n) + " of them") + " will come every working day, for " + coinText(kWage) + (n == 1 ? "." : " each.")};
}

// Hours go in; when a stage runs out of materials, work stops there. At the end it becomes a house.
void Region::laid(int house, float hours, float skill) {
  Dwelling& h = homestead_->houses[ix(house)]; const Span s = spanOf(town(h.town).L(h.place), h.plan); float stop = 0; for (int k = 0; k < 3; ++k) { if (h.have[k] + 0.01f < s.need[k]) break; stop += s.hours[k]; }
  const float did = std::max(0.0f, std::min(hours, stop - h.work)); h.work += did; h.craft += did * clampf(skill, 0, 1); if (h.work + 0.01f >= s.hours[0] + s.hours[1] + s.hours[2]) finishHouse(house);
}
float Region::houseGrade(const Dwelling& h, int32_t today) const {
  const Matter &w = matterOf(h.plan.walls), &r = matterOf(h.plan.roof); float v = 0.9f + w.hard * 0.35f + w.lustre * 0.6f + r.hard * 0.15f + r.lustre * 0.3f + 0.5f * h.craft / std::max(1.0f, h.work), shelf = 0; for (const Thing& t : h.shown) shelf += beautyOf(t, today); return clampf(v + std::min(0.8f, shelf * 0.16f), 0.5f, 3);
}
void Region::finishHouse(int house) {
  Dwelling& h = homestead_->houses[ix(house)]; Town& c = at(h.town); h.done = true; h.finished = c.today(); h.hands = 0; Place& p = c.L(h.place); layRooms(h); p.built = true; p.damage = 0; p.fire = 0; p.burns = houseBurns(h.plan); p.grade = houseGrade(h, c.today()); ++homestead_->changes; const Id me = c.player_; if (me < 0) return;
  const int32_t e = c.happen(Ev::Raised, me, None, h.place, 0, 2); c.noteLife(me, e); c.witness(e, h.place); c.P(me).joy = 100; c.P(me).mood = clampf(c.P(me).mood + 30, -100, 100); int came = 0; std::string first; for (const Person& q : c.people_) { const Rel* r = c.findRel(q.id, me); if (!r || r->affection < 25 || !q.alive || !q.inTown || q.player) continue; c.learn(c.P(q.id), e, me, None, 0, 1); c.P(q.id).joy = clampf(q.joy + 15, 0, 100); Rel& k = c.rel(q.id, me); k.respect = clampf(k.respect + 6, -100, 100); if (came++ == 0) first = q.given; }
  std::string moved; if (homeTown() < 0 || (homeTown() == h.town && !c.hearth_.bought)) { Household& mine = c.houseOf(c.P(me)); if (mine.home >= 0 && c.L(mine.home).household == mine.id) c.L(mine.home).household = None; mine.home = h.place; p.household = mine.id; c.hearth_.bought = true; c.hearth_.missed = 0; moved = " You sleep there that night, on the floor, on purpose."; }
  h.diary.push_back("The last nail goes in. It is a house." + (came == 0 ? std::string() : came == 1 ? " " + first + " brings bread and salt." : " " + first + " and " + std::to_string(came - 1) + (came == 2 ? " other bring" : " others bring") + " bread and salt, and stay until late.") + moved);
}
void Region::layRooms(const Dwelling& h) { Town& c = at(h.town); Place& p = c.L(h.place); p.rooms.clear(); p.doors.clear(); p.stairs.clear(); p.furniture.clear(); p.floors = 1; p.cellar = false; Rng none(1); c.buildInterior(p, none, &h.plan); }

DeedResult Region::changeRoom(Id place, bool up, int room, Chamber to) {
  sync(); const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || !homestead_->houses[ix(i)].done) return {false, "Finish the house first."}; if (!town(player_).L(place).yours) return {false, "It isn't yours any more."}; if (outside_ || depths_->inside >= 0) return {false, "You are not there."}; Dwelling& h = homestead_->houses[ix(i)]; std::vector<C>& l = up ? h.plan.upper : h.plan.ground; if (room < 0 || room >= static_cast<int>(l.size()) || to >= C::Count) return {false, "There is no such room."}; if (l[ix(room)] == to) return {false, "It already is."}; if (up && to == C::Forge) return {false, "Nobody puts a forge upstairs twice."}; Town& c = at(player_); if (!c.L(place).usable()) return {false, "It has to be mended first."};
  int beds = 0; for (C x : h.plan.ground) beds += x == C::Bedroom; for (C x : h.plan.upper) beds += x == C::Bedroom; if (beds == 1 && l[ix(room)] == C::Bedroom) return {false, "You have to sleep somewhere."}; Household& mine = c.houseOf(c.P(c.player_)); if (mine.coin < 25) return {false, "It would take 25 coins of timber and nails."}; mine.coin -= 25; c.treasury_ += 25; l[ix(room)] = to; layRooms(h); ++homestead_->changes; advance(240); return {true, std::string("You clear it out, and sweep, and by the end of the afternoon it is a ") + chamberName(to) + "."};
}
DeedResult Region::showThing(Id place, int32_t thing) {
  const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || !homestead_->houses[ix(i)].done) return {false, "Finish the house first."}; if (!town(player_).L(place).yours) return {false, "It isn't yours any more."}; if (outside_ || depths_->inside >= 0) return {false, "You are not there."}; Dwelling& h = homestead_->houses[ix(i)]; const Thing* t = craft_->find(thing); if (!t || !finished(t->form)) return {false, "That isn't something to put on a shelf."}; if (h.shown.size() >= 24) return {false, "There is no room left on the shelves."}; Thing one = *t; one.count = 1; const std::string name = thingName(one, static_cast<int32_t>(now_ / kDay));
  h.shown.push_back(one); for (size_t k = 0; k < craft_->things.size(); ++k) if (craft_->things[k].id == thing && --craft_->things[k].count <= 0) { craft_->things.erase(craft_->things.begin() + static_cast<std::ptrdiff_t>(k)); if (craft_->wield == thing) craft_->wield = -1; if (craft_->wear == thing) craft_->wear = -1; break; } at(h.town).L(h.place).grade = houseGrade(h, static_cast<int32_t>(now_ / kDay)); return {true, capital(name) + " goes where you will see it when you come in."};
}
DeedResult Region::takeDown(Id place, int n) {
  const int i = player_ < 0 ? -1 : houseAt(player_, place); if (i < 0 || outside_ || depths_->inside >= 0) return {false, "You are not there."}; Dwelling& h = homestead_->houses[ix(i)]; if (n < 0 || n >= static_cast<int>(h.shown.size())) return {false, "It isn't there."}; if (craft_->things.size() >= 80) return {false, "You can't carry any more kinds of thing."}; Thing t = h.shown[ix(n)]; t.id = craft_->next++; craft_->things.push_back(t); h.shown.erase(h.shown.begin() + n); at(h.town).L(h.place).grade = houseGrade(h, static_cast<int32_t>(now_ / kDay)); return {true, "You take it down again."};
}

// Late every afternoon: what the hired hands did, and who else came.
void Region::homesteads() {
  Homestead& w = *homestead_;
  for (size_t i = 0; i < w.houses.size(); ++i) if (!town(w.houses[i].town).L(w.houses[i].place).yours) { for (Thing& t : w.houses[i].shown) if (craft_->things.size() < 200) { t.id = craft_->next++; craft_->things.push_back(t); } w.houses.erase(w.houses.begin() + static_cast<std::ptrdiff_t>(i--)); }
  for (size_t i = 0; i < w.houses.size(); ++i) {
    if (w.houses[i].done) continue;
    Dwelling& h = w.houses[i]; Town& c = at(h.town); const Id me = c.player_; if (me < 0 || dateOf(now_).weekday == kRestDay) continue; Rng dice; dice.s = w.dice; const bool wet = c.weather().rain > 0.5f; std::string line; float hours = 0, skill = 0;
    const Need n = houseStage(static_cast<int>(i)); if (h.have[static_cast<int>(n)] + 0.01f < houseNeeds(static_cast<int>(i), n)) { w.dice = dice.s; continue; }
    if (h.hands > 0 && player_ >= 0) { Household& purse = at(player_).houseOf(at(player_).P(at(player_).player_)); const int paid = std::min(static_cast<int>(h.hands), static_cast<int>(purse.coin / kWage)); purse.coin -= kWage * static_cast<float>(paid); c.treasury_ += kWage * static_cast<float>(paid); hours += static_cast<float>(paid) * (wet ? 5.5f : 7.0f); skill += static_cast<float>(paid) * 7 * 0.55f; if (paid < h.hands) { line = "You couldn't pay everybody, and " + std::string(paid == 0 ? "nobody" : "only " + std::to_string(paid)) + " stayed."; h.hands = static_cast<int16_t>(paid); } }
    std::vector<Id> came; for (const Person& q : c.people_) { if (came.size() >= 5) break; if (!c.resident(q) || q.injury > 0.2f || q.illness > 0.1f || q.away || q.jailUntilDay > c.today()) continue; const Rel* r = c.findRel(q.id, me); if (!r || r->affection < 32) continue; const int a = c.age(q); if (a < 14 || a > 70) continue; if (dice.chance((q.business < 0 ? 0.35f : 0.14f) * (0.6f + r->affection * 0.008f + q.trait[Kindness] * 0.3f))) came.push_back(q.id); }
    for (Id q : came) { hours += 3.5f; skill += 3.5f * (0.3f + c.P(q).skill[static_cast<int>(PlaceKind::Builder)] * 0.007f); Rel& r = c.rel(q, me); r.familiarity = clampf(r.familiarity + 4, 0, 100); r.affection = clampf(r.affection + 1.5f, -100, 100); Rel& k = c.rel(me, q); k.affection = clampf(k.affection + 3, -100, 100); c.P(q).social = clampf(c.P(q).social + 12, 0, 100); }
    if (!came.empty()) { const std::string who = c.P(came[0]).given; line += (line.empty() ? "" : " ") + (came.size() == 1 ? who : who + " and " + (came.size() == 2 ? c.P(came[1]).given : std::to_string(came.size() - 1) + " others")) + (dice.chance(0.5f) ? " turned up with their own tools and wouldn't hear about money." : n == Need::Roof ? " spent the afternoon passing things up the ladder." : " stayed until the light went."); }
    w.dice = dice.s; if (hours > 0) laid(static_cast<int>(i), hours, skill / hours); Dwelling& g = w.houses[i]; if (!line.empty() && !g.done) g.diary.push_back(line); if (g.diary.size() > 30) g.diary.erase(g.diary.begin());
  }
}

bool Region::housesSound() const {
  const Homestead& w = *homestead_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; if (w.houses.size() > 200) return false;
  for (const Dwelling& h : w.houses) {
    if (h.town < 0 || h.town >= size() || h.place < 0 || h.place >= static_cast<Id>(town(h.town).places_.size()) || !ok(h.work, 0, 100000) || !ok(h.craft, 0, 100000) || h.hands < 0 || h.hands > kMostHands || h.plan.ground.size() > 4 || h.plan.upper.size() > 4 || h.plan.walls >= S::Count || h.plan.roof >= S::Count || h.shown.size() > 100 || h.diary.size() > 200) return false;
    const Place& p = town(h.town).L(h.place); if (p.outdoor || p.kind != PlaceKind::House) return false;
    for (float v : h.have) if (!ok(v, 0, 100000)) return false;
    for (C c : h.plan.ground) if (c >= C::Count) return false;
    for (C c : h.plan.upper) if (c >= C::Count) return false;
    for (const Thing& t : h.shown) if (!thingSound(t)) return false; }
  return true;
}

}  // namespace hz
