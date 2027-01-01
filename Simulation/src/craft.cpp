// The player's hands: picking things up, working on them, using them, selling them and giving them away. What
// happens to a material is decided in matter.cpp; where it can be done, and who cares, is decided here.
#include "horizon/region.h"
#include <algorithm>
#include <cmath>

namespace hz {
namespace {
using S = Stuff; using F = Form; using B = PlaceKind;
size_t ix(int i) { return static_cast<size_t>(i); }
float sq(float v) { return v * v; }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string listed(const std::vector<std::string>& l) { std::string s; for (size_t i = 0; i < l.size(); ++i) s += (i == 0 ? "" : i + 1 == l.size() ? " and " : ", ") + l[i]; return s; }
bool several(const Thing& t) { return t.form == F::Beads || t.form == F::Boots; }

// What grows where, and when: a bit for each season, spring first.
struct Wild { Ground where; S stuff; float plenty; int seasons; };
constexpr Wild kWild[] = {
  {Ground::Fields, S::Barley, 0.5f, 4}, {Ground::Fields, S::Nettle, 0.9f, 3}, {Ground::Fields, S::Mint, 0.5f, 7}, {Ground::Fields, S::Thyme, 0.5f, 7}, {Ground::Fields, S::Yarrow, 0.6f, 6}, {Ground::Fields, S::Poppy, 0.35f, 2},
  {Ground::Fields, S::Berries, 0.8f, 4}, {Ground::Fields, S::Apple, 0.6f, 4}, {Ground::Fields, S::Flax, 0.45f, 2}, {Ground::Fields, S::Egg, 0.3f, 1}, {Ground::Fields, S::Feather, 0.35f, 15}, {Ground::Fields, S::Woad, 0.3f, 6}, {Ground::Fields, S::Weld, 0.3f, 2},
  {Ground::Fields, S::Madder, 0.25f, 12}, {Ground::Fields, S::Turnip, 0.45f, 12}, {Ground::Fields, S::Chalk, 0.25f, 15}, {Ground::Fields, S::Wool, 0.2f, 1},
  {Ground::Woods, S::Oak, 0.8f, 15}, {Ground::Woods, S::Pine, 0.8f, 15}, {Ground::Woods, S::Yew, 0.15f, 15}, {Ground::Woods, S::Resin, 0.45f, 15}, {Ground::Woods, S::Nuts, 0.8f, 4}, {Ground::Woods, S::Mushroom, 0.8f, 4}, {Ground::Woods, S::Mushroom, 0.3f, 1},
  {Ground::Woods, S::Redcap, 0.45f, 4}, {Ground::Woods, S::Berries, 0.45f, 2}, {Ground::Woods, S::Honey, 0.2f, 2}, {Ground::Woods, S::Beeswax, 0.15f, 2}, {Ground::Woods, S::Nightshade, 0.3f, 6}, {Ground::Woods, S::Antler, 0.3f, 1}, {Ground::Woods, S::Feather, 0.25f, 15}, {Ground::Woods, S::Bone, 0.2f, 15},
  {Ground::Water, S::Fish, 0.6f, 15}, {Ground::Water, S::Mussels, 0.45f, 13}, {Ground::Water, S::Reed, 0.9f, 15}, {Ground::Water, S::Clay, 0.8f, 15}, {Ground::Water, S::Sand, 0.8f, 15}, {Ground::Water, S::Willow, 0.7f, 15}, {Ground::Water, S::Mint, 0.4f, 3}, {Ground::Water, S::Flint, 0.3f, 15}, {Ground::Water, S::Salt, 0.35f, 6},
  {Ground::Hills, S::Stone, 1, 15}, {Ground::Hills, S::Flint, 0.6f, 15}, {Ground::Hills, S::Coal, 0.25f, 15}, {Ground::Hills, S::IronOre, 0.35f, 15}, {Ground::Hills, S::CopperOre, 0.2f, 15}, {Ground::Hills, S::TinOre, 0.12f, 15}, {Ground::Hills, S::SilverOre, 0.035f, 15}, {Ground::Hills, S::Chalk, 0.3f, 15}, {Ground::Hills, S::Thyme, 0.4f, 2}, {Ground::Hills, S::Bone, 0.25f, 15}};

// What a business will let go of unworked, and which of its goods that comes out of.
struct Raw { B who; S stuff; Good good; float each; };
constexpr Raw kRaw[] = {
  {B::Farm, S::Barley, Good::Grain, 1}, {B::Farm, S::Turnip, Good::Vegetables, 1}, {B::Farm, S::Milk, Good::Count, 0}, {B::Farm, S::Egg, Good::Count, 0}, {B::Farm, S::Flax, Good::Count, 0}, {B::Mill, S::Barley, Good::Grain, 1}, {B::Pasture, S::Wool, Good::Wool, 0.7f}, {B::Pasture, S::Milk, Good::Count, 0}, {B::Butcher, S::Meat, Good::Meat, 1}, {B::Butcher, S::Fat, Good::Count, 0}, {B::Butcher, S::Hide, Good::Count, 0}, {B::Butcher, S::Bone, Good::Count, 0},
  {B::Fishery, S::Fish, Good::Fish, 1}, {B::Fishery, S::Mussels, Good::Count, 0}, {B::Fishery, S::Salt, Good::Count, 0}, {B::Tavern, S::Honey, Good::Count, 0}, {B::Woodcutter, S::Oak, Good::Wood, 1}, {B::Woodcutter, S::Pine, Good::Wood, 0.6f}, {B::Woodcutter, S::Yew, Good::Wood, 1.6f}, {B::Woodcutter, S::Charcoal, Good::Wood, 1}, {B::Carpenter, S::Oak, Good::Wood, 1}, {B::Carpenter, S::Pine, Good::Wood, 0.6f},
  {B::Mine, S::IronOre, Good::Iron, 0.4f}, {B::Mine, S::CopperOre, Good::Iron, 0.4f}, {B::Mine, S::TinOre, Good::Iron, 0.5f}, {B::Mine, S::Coal, Good::Count, 0}, {B::Smithy, S::IronOre, Good::Iron, 0.4f}, {B::Smithy, S::Coal, Good::Count, 0}, {B::Weaver, S::Wool, Good::Wool, 0.7f}, {B::Weaver, S::Flax, Good::Count, 0}, {B::Weaver, S::Madder, Good::Count, 0}, {B::Weaver, S::Woad, Good::Count, 0}, {B::Weaver, S::Weld, Good::Count, 0}, {B::Tailor, S::Wool, Good::Count, 0},
  {B::Apothecary, S::Yarrow, Good::Count, 0}, {B::Apothecary, S::Willow, Good::Count, 0}, {B::Apothecary, S::Poppy, Good::Count, 0}, {B::Apothecary, S::Mint, Good::Count, 0}, {B::Apothecary, S::Beeswax, Good::Count, 0}, {B::Store, S::Salt, Good::Count, 0}, {B::Store, S::Honey, Good::Count, 0}, {B::Store, S::Beeswax, Good::Count, 0}, {B::Store, S::Clay, Good::Count, 0}, {B::Store, S::Sand, Good::Count, 0}, {B::Store, S::Flint, Good::Count, 0}};

bool hearthed(Verb v) { return v == Verb::Boil || v == Verb::Bake || v == Verb::Dry; }
bool holds(const Place& p, FurnKind k) { for (const Furn& f : p.furniture) if (f.kind == k) return true; return false; }
Thing rawThing(S s, int32_t today) { Thing t; t.parts = {{s, 1}}; t.made = today; t.how = stuffName(s); t.work = 0; return t; }
bool alike(const Thing& a, const Thing& b) {
  if (a.form != b.form || a.parts.size() != b.parts.size() || a.made != b.made || a.kept != b.kept || a.tint != b.tint || a.size != b.size || a.cooked != b.cooked || a.burnt != b.burnt || a.dry != b.dry || a.work != b.work || a.edge != b.edge || a.temper != b.temper || a.polish != b.polish || a.fired != b.fired || a.hafted != b.hafted || a.strung != b.strung || a.leather != b.leather || a.name != b.name || a.how != b.how || a.charm != b.charm || a.charmed != b.charmed) return false;
  for (size_t i = 0; i < a.parts.size(); ++i) if (a.parts[i].stuff != b.parts[i].stuff || a.parts[i].share != b.parts[i].share) return false;
  return true;
}
constexpr size_t kBag = 80;
void addTo(Craft& w, Thing t) { for (Thing& o : w.things) if (alike(o, t)) { o.count = std::min(9999, o.count + t.count); return; } if (w.things.size() >= kBag) return; t.id = w.next++; w.things.push_back(std::move(t)); }
void takeFrom(Craft& w, int32_t id, int n) { for (size_t i = 0; i < w.things.size(); ++i) if (w.things[i].id == id) { w.things[i].count -= n; if (w.things[i].count <= 0) { w.things.erase(w.things.begin() + static_cast<std::ptrdiff_t>(i)); if (w.wield == id) w.wield = -1; if (w.wear == id) w.wear = -1; } return; } }

// ---- what one person likes. The same person always likes the same things.
enum { Sweet, Sharp, Salty, Savoury, Scented };
constexpr const char* kFlavour[] = {"sweet things", "anything sharp enough to make you wince", "salt, more of it than is good for me", "something savoury that has been on the fire all day", "things that smell of herbs"};
constexpr const char* kKind[] = {"wood", "metal", "cloth", "clay or glass", "bone and horn"};
constexpr const char* kHue[] = {"red", "blue", "yellow", "green", "black", "white"};
struct Taste { int flavour, kind, hue; F want; };
Taste tasteFor(const Person& p, bool child) {
  const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 0x9e37u + 77u); Taste t{static_cast<int>(h % 5), static_cast<int>((h >> 8) % 5), static_cast<int>((h >> 16) % 6), F::Figure}; if (child) { t.flavour = Sweet; return t; }
  switch (p.hobby) { case Hobby::Fishing: t.want = F::Boots; break; case Hobby::Reading: t.want = F::Candle; break; case Hobby::Gardening: t.want = F::Jar; break; case Hobby::Fiddle: case Hobby::Singing: t.want = F::Flute; break; case Hobby::Carving: t.want = F::Knife; break; case Hobby::Stargazing: t.want = F::Cloak; break; case Hobby::Dice: t.want = F::Ring; break; case Hobby::Sketching: t.want = F::Figure; break; case Hobby::Foraging: t.want = F::Bowl; break; default: break; }
  return t;
}
int hueOf(uint32_t c) { const int r = static_cast<int>(c >> 16 & 255), g = static_cast<int>(c >> 8 & 255), b = static_cast<int>(c & 255), top = std::max({r, g, b}), low = std::min({r, g, b}); if (top < 60) return 4; if (top - low < 34) return top > 185 ? 5 : -1; return b == top ? 1 : g == top ? 3 : g > (r + b) / 2 + 8 && r - g < 90 ? 2 : 0; }
int kindOf(const Thing& t) { if (t.form == F::Cloth || t.form == F::Thread || (worn(t.form) && t.form != F::Plate)) return 2; const S s = t.parts[0].stuff; return t.fired > 0 ? (s == S::Clay || s == S::Sand ? 3 : 1) : s >= S::Oak && s <= S::Reed ? 0 : s == S::Bone || s == S::Antler || s == S::GreatBone ? 4 : s == S::Clay ? 3 : -1; }
}  // namespace

// ---------------------------------------------------------------- what people make of it

// How pleased they would be, about -1 to 1, and the reason if there is one.
float Town::delight(const Person& p, const Thing& t, std::string* why) const {
  const int day = today(); const bool child = age(p) < 12; const Taste k = tasteFor(p, child); const Matter m = matterOf(t, day); const auto because = [&](const std::string& s) { if (why && why->empty()) *why = s; };
  if (edible(t)) {
    float v = tasteOf(t, day) * 0.75f; const float thin = std::max(0.25f, 1 - m.water); const float hit = k.flavour == Sweet ? m.sweet : k.flavour == Sharp ? m.sour * 1.3f : k.flavour == Salty ? m.salt * 3 : k.flavour == Savoury ? m.savour : m.scent; if (v > -0.1f && hit / thin > 0.3f) { v += 0.35f; because(k.flavour == Sweet ? "It's sweet. How did you know?" : k.flavour == Sharp ? "Oh, that's sharp. That's wonderful." : k.flavour == Salty ? "Properly salted. Nobody ever salts it properly." : k.flavour == Savoury ? "That tastes like my mother's kitchen." : "Smell that. No, really, smell it."); }
    if (p.food < 30 && m.nourish > 0.2f) { v += 0.4f; because("I haven't eaten since yesterday."); } if (m.heal > 0.15f && (p.illness > 0.1f || p.injury > 0.1f)) { v += 0.7f; because("I can feel that working already."); } if (m.strong > 0.3f && p.faith > 85) v -= 0.2f; return clampf(v, -1, 1);
  }
  if (!finished(t.form) && t.form != F::Cloth) { const float v = std::min(0.35f, worthOf(t, day) * 0.01f); because(v > 0.2f ? "This must be worth something." : "That's... thank you. What is it for?"); return v; }
  float v = 0.05f + beautyOf(t, day) * 0.55f + t.work * 0.3f; if (t.work < 0.25f) { v -= 0.1f; if (child) v += 0.3f; }
  if (t.form == k.want) { v += 0.35f; because(child ? "It's looking at me! What's its name?" : "I've wanted one of these for years."); } if (kindOf(t) == k.kind) { v += 0.18f; because(std::string("I've always liked things made of ") + kKind[k.kind] + "."); } if (hueOf(thingColour(t, day)) == k.hue) { v += 0.18f; because(k.hue == 4 ? "Black. That's my colour." : std::string("And it's ") + kHue[k.hue] + "."); }
  if ((t.form == F::Boots || t.form == F::Cloak || t.form == F::Shirt || t.form == F::Pot) && p.household >= 0 && houseOf(p).coin < 80) { v += 0.3f; because("I couldn't have bought this. You know that, don't you?"); }
  return clampf(v, -1, 1);
}
std::string Town::tasteTalk(const Person& p) const {
  const bool child = age(p) < 12; const Taste k = tasteFor(p, child); const Rel* r = player_ >= 0 ? findRel(p.id, player_) : nullptr; const float near = r ? r->affection : 0; std::string s;
  if (craft_) for (size_t i = craft_->kept.size(); i-- > 0;) if (craft_->kept[i].soul == p.soul && craft_->kept[i].liked > 0.25f) { s = std::string("I still have ") + craft_->kept[i].what + " you made me. "; break; }
  if (child) return s + "Animals. If you made me an animal I would call it something. And honey. And anything " + kHue[k.hue] + ".";
  s += std::string("To eat? ") + capital(kFlavour[k.flavour]) + "."; if (near < 8) return s + " Why do you ask?";
  s += std::string(" And I'd sooner have one thing made of ") + kKind[k.kind] + " than ten of anything else, and I'd have it " + kHue[k.hue] + " if I could choose."; if (near < 24) return s;
  const std::string want = formName(k.want); return s + " What I've really always wanted is " + (several(Thing{0, k.want, {}}) ? "a good pair of " + want : "a good " + want) + ".";
}

// ---------------------------------------------------------------- finding things

float Region::armed() const { const Thing* t = craft_ && craft_->wield >= 0 ? craft_->find(craft_->wield) : nullptr; return t ? weaponOf(*t, static_cast<int32_t>(now_ / kDay)) * 1.4f + 0.35f * std::max(charmed(School::Curse), charmed(School::Fire)) : 0.0f; }
float Region::turned(float hit) const { const Thing* t = craft_ && craft_->wear >= 0 ? craft_->find(craft_->wear) : nullptr; hit *= 1 - 0.35f * charmed(School::Ward); return t ? hit * (1 - 0.6f * guardOf(*t, static_cast<int32_t>(now_ / kDay))) : hit; }

std::vector<Growing> Region::growing(Ground g) const {
  std::vector<Growing> out; if (player_ < 0 || g >= Ground::Count) return out; const Vec2 at0 = playerCell(); const int cx = static_cast<int>(at0.x), cy = static_cast<int>(at0.y), reach = outside_ ? 1 : 5; int fields = 0, woods = 0, wet = 0, hills = 0, high = 0, sea = 0;
  for (int y = cy - reach; y <= cy + reach; ++y) for (int x = cx - reach; x <= cx + reach; ++x) if (x >= 0 && y >= 0 && x < map_.n && y < map_.n) { const Land l = map_.at(x, y); if (l == Land::Plain || l == Land::Meadow) ++fields; else if (l == Land::Forest) ++woods; else if (l == Land::Hill) ++hills; else if (l == Land::Mountain) { ++hills; ++high; } else { ++wet; if (l == Land::Sea) ++sea; } }
  const int have = g == Ground::Fields ? fields : g == Ground::Woods ? woods : g == Ground::Water ? wet : hills; if (have == 0) return out;
  const float cells = static_cast<float>(sq(static_cast<float>(2 * reach + 1))), much = clampf(0.45f + static_cast<float>(have) / cells * 2.2f, 0.45f, 1.15f), ore = (high > 0 ? 1.6f : 1.0f) * (!outside_ && sites_[ix(player_)].living == Living::Mining ? 1.4f : 1.0f); const int season = 1 << static_cast<int>(dateOf(now_).season);
  for (const Wild& w : kWild) if (w.where == g && (w.seasons & season)) { if (w.stuff == S::Salt && sea == 0) continue; const bool dug = w.stuff >= S::Coal && w.stuff <= S::SilverOre && w.stuff != S::Charcoal && w.stuff != S::Ash; out.push_back({w.stuff, clampf(w.plenty * much * (dug ? ore : 1.0f), 0, 1)}); }
  std::stable_sort(out.begin(), out.end(), [](const Growing& a, const Growing& b) { return a.plenty > b.plenty; }); return out;
}

DeedResult Region::gather(Ground g, Stuff want) {
  sync(); if (player_ < 0) return {false, ""}; if (depths_->inside >= 0) return {false, "Not from in here."}; if (wilds_->facing >= 0) return {false, facingText()};
  const std::vector<Growing> l = growing(g); if (l.empty()) return {false, g == Ground::Fields ? "There are no fields near here." : g == Ground::Woods ? "There are no woods near here." : g == Ground::Water ? "There is no river or shore near here." : "There are no hills near here."};
  Town& c = at(player_); if (c.P(c.player_).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."}; if (craft_->things.size() + 8 > kBag) return {false, "You can't carry any more kinds of thing. Use some, sell some, or leave some behind."};
  bool there = want >= S::Count; float sum = 0; std::vector<float> chance; for (const Growing& w : l) { const bool this1 = w.stuff == want; there = there || this1; chance.push_back(w.plenty * (this1 ? 7.0f : 1.0f)); sum += chance.back(); } if (!there) return {false, std::string("There are no ") + stuffName(want) + " to be found there now."};
  if (!outside_) leaveTown();
  advance(150);
  Craft& w = *craft_; Rng dice; dice.s = w.dice; std::vector<int> got(ix(kStuffs), 0); const int n = 4 + static_cast<int>(w.forage * 0.05f) + dice.below(3); int found = 0;
  for (int i = 0; i < n; ++i) { float r = dice.unit() * sum; size_t k = 0; while (k + 1 < l.size() && r >= chance[k]) { r -= chance[k]; ++k; } const float sure = 0.55f + w.forage * 0.004f + l[k].plenty * 0.3f; if (!dice.chance(sure)) continue; const int many = l[k].plenty > 0.6f ? 2 : 1; got[ix(static_cast<int>(l[k].stuff))] += many; found += many; }
  if (const float nose = noses(Kin::Pig); nose > 0 && g == Ground::Woods && dice.chance(0.4f + nose * 0.5f)) { got[ix(static_cast<int>(S::Mushroom))] += 2; ++found; }  // from a hand down, under the oaks
  w.dice = dice.s; w.forage = std::min(100.0f, w.forage + 1.6f * (1 - w.forage / 110)); const int32_t day = static_cast<int32_t>(now_ / kDay); std::vector<std::string> names;
  for (int i = 0; i < kStuffs; ++i) if (got[ix(i)] > 0) { Thing t = rawThing(static_cast<S>(i), day); t.count = got[ix(i)]; addTo(w, t); names.push_back((got[ix(i)] > 1 ? std::to_string(got[ix(i)]) + " " : std::string()) + stuffName(static_cast<S>(i))); }
  if (!outside_) { enterTown(player_); watchPlayer(); }
  const char* const where = g == Ground::Fields ? "You go along the hedges and the edges of the fields." : g == Ground::Woods ? "You go in under the trees, and keep the light behind you." : g == Ground::Water ? "You walk the bank with your boots in your hand." : "You go up among the stones, and look for what the rain has washed out.";
  return {found > 0, std::string(where) + (found ? " You come back with " + listed(names) + "." : " You come back with wet feet and nothing else.")};
}

DeedResult Region::glean(int id) {
  if (player_ < 0 || id < 0 || id >= static_cast<int>(sights_->list.size())) return {false, "There is nothing there."};
  const Landmark& m = sights_->list[ix(id)]; const S s = gleaning(m.kind); if (s == S::Count) return {false, ""};
  if (outside_ && (std::fabs(static_cast<float>(m.x) + 0.5f - cell_.x) > 1.5f || std::fabs(static_cast<float>(m.y) + 0.5f - cell_.y) > 1.5f)) return {false, "You would have to be there."};
  Craft& w = *craft_; if (w.picked.size() < sights_->list.size()) w.picked.resize(sights_->list.size(), -1); const int32_t day = static_cast<int32_t>(now_ / kDay); int32_t& last = w.picked[ix(id)]; if (last >= 0 && day - last < kDaysPerSeason) return {false, std::string("You took what ") + stuffName(s) + " there was. Leave it a season."}; if (w.things.size() >= kBag) return {false, "You can't carry any more kinds of thing."};
  last = day; Thing t = rawThing(s, day); t.count = s == S::StarIron ? 3 : 2; const int n = t.count; addTo(w, t);
  return {true, std::string(s == S::StarIron ? "In the scar where it struck the ground there are lumps of dark metal, too heavy for their size." : s == S::WoodAgate ? "Where a trunk has cracked, the heart of it has turned to banded stone." : s == S::RainbowSalt ? "Along the lip of the pools the salt has dried in colours." : s == S::OldAmber ? "Down among the roots there is amber as big as an egg, and older than the tree." : s == S::GreatBone ? "A piece of it has come away, white and heavy, and closer in the grain than any ivory." : s == S::FallsMoss ? "Behind the water there is a moss that grows nowhere else, and it is warm to the touch." : s == S::SeaSilk ? "Under the rock at low tide the big shells have left their threads, like gold hair." : "Near the top the rock is split, and there are crystals standing in the split like teeth.") + " You take " + std::to_string(n) + "."};
}
Stuff Region::gleaning(LandmarkKind k) { switch (k) { case LandmarkKind::SkyStone: return S::StarIron; case LandmarkKind::StoneWood: return S::WoodAgate; case LandmarkKind::Terraces: return S::RainbowSalt; case LandmarkKind::Elder: return S::OldAmber; case LandmarkKind::Bones: return S::GreatBone; case LandmarkKind::Falls: return S::FallsMoss; case LandmarkKind::Stack: return S::SeaSilk; case LandmarkKind::Horn: return S::HornCrystal; default: return S::Count; } }

// ---------------------------------------------------------------- buying and selling

namespace {
bool wants(B k, const Thing& t, int32_t day) {
  const Matter m = matterOf(t, day); const bool eats = edible(t); const int of = kindOf(t); if (rot(t, day) > 1) return false;
  switch (k) { case B::Store: return !eats || t.form >= F::Loaf || m.worth > 3; case B::Bakery: return t.form == F::Loaf || t.form == F::Powder; case B::Tavern: return eats && (t.form == F::Liquid || t.form == F::Loaf || t.form == F::Cooked || matterOf(t.parts[0].stuff).savour > 0.5f); case B::Butcher: return eats && t.form == F::Raw && m.savour > 0.5f; case B::Apothecary: return m.heal > 0.12f || m.calm > 0.25f || m.venom > 0.4f; case B::Smithy: return of == 1 || m.metal > 0.3f || m.burn > 0.93f; case B::Carpenter: return of == 0 || of == 4; case B::Weaver: return m.fibre > 0.5f || m.dye > 0.8f; case B::Tailor: return of == 2 || t.leather; case B::Mill: return t.parts[0].stuff == S::Barley && t.form == F::Raw; default: return false; }
}
Good goodOf(const Thing& t, B k) { return t.form == F::Loaf ? Good::Bread : t.form == F::Cloth ? Good::Cloth : worn(t.form) && t.form != F::Plate ? Good::Clothes : k == B::Apothecary && t.form != F::Raw ? Good::Medicine : t.form == F::Raw && t.parts[0].stuff == S::Wool ? Good::Wool : t.form == F::Raw && t.parts[0].stuff == S::Barley ? Good::Grain : k == B::Store && finished(t.form) ? Good::Luxury : Good::Count; }
}  // namespace

std::string Region::shopRefusal() const {
  if (player_ < 0 || outside_ || depths_->inside >= 0) return "There is nobody here to trade with.";
  const Town& c = town(player_); const Person& me = c.P(c.player_); const Place& pl = c.L(me.act.place);
  if (pl.business < 0 || pl.kind == B::Temple || pl.kind == B::Watch || pl.kind == B::Hall || pl.kind == B::School || pl.kind == B::Builder) return "This is not a shop.";
  const Business& b = c.B(pl.business); if (!b.open || !pl.usable()) return b.name + " is shut."; const int h = static_cast<int>(now_ % kDay) / 60; if (h < 6 || h >= (pl.kind == B::Tavern ? 24 : 20)) return b.name + " is shut at this hour."; return "";
}
std::vector<Offer> Region::offers() const {
  std::vector<Offer> out; if (!shopRefusal().empty()) return out; const Town& c = town(player_); const Business& b = c.B(c.L(c.P(c.player_).act.place).business); const bool city = c.kind_ == SiteKind::City;
  for (const Raw& r : kRaw) if (r.who == b.kind) { if (r.good != Good::Count && b.stock[static_cast<int>(r.good)] < r.each) continue; const float base = matterOf(r.stuff).worth, market = r.good != Good::Count ? c.price(r.good) / goodInfo(r.good).base : 1.0f; out.push_back({r.stuff, std::max(1.0f, std::ceil(base * market * (city ? 1.45f : 1.25f)))}); }
  return out;
}
DeedResult Region::buyStuff(Stuff s, int n) {
  sync(); const std::string shut = shopRefusal(); if (!shut.empty()) return {false, shut}; n = clampi(n, 1, 20); Town& c = at(player_); Business& b = c.B(c.L(c.P(c.player_).act.place).business); Household& mine = c.houseOf(c.P(c.player_)); if (craft_->things.size() >= kBag) return {false, "You can't carry any more kinds of thing."};
  for (const Offer& o : offers()) if (o.stuff == s) { for (const Raw& r : kRaw) if (r.who == b.kind && r.stuff == s && r.good != Good::Count) n = std::min(n, static_cast<int>(b.stock[static_cast<int>(r.good)] / r.each)); n = std::min(n, static_cast<int>(mine.coin / o.price)); if (n < 1) return {false, "You can't pay for that."}; const float cost = o.price * static_cast<float>(n); mine.coin -= cost; b.coin += cost; b.soldToday += cost; for (const Raw& r : kRaw) if (r.who == b.kind && r.stuff == s && r.good != Good::Count) b.stock[static_cast<int>(r.good)] = std::max(0.0f, b.stock[static_cast<int>(r.good)] - r.each * static_cast<float>(n)); Thing t = rawThing(s, static_cast<int32_t>(now_ / kDay)); t.count = n; addTo(*craft_, t); return {true, "You buy " + (n > 1 ? std::to_string(n) + " " : std::string()) + stuffName(s) + " for " + coinText(cost) + "."}; }
  return {false, "They don't have any."};
}
float Region::offerFor(int32_t id) const {
  const Thing* t = craft_->find(id); if (!t || !shopRefusal().empty()) return 0; const Town& c = town(player_); const Id bid = c.L(c.P(c.player_).act.place).business; const Business& b = c.B(bid); const int32_t day = static_cast<int32_t>(now_ / kDay); if (!wants(b.kind, *t, day)) return 0;
  float full = 0; for (const Sale& s : craft_->sales) if (s.town == player_ && s.business == bid) full = std::max(0.0f, s.full - static_cast<float>(day - s.day)); const Good g = goodOf(*t, b.kind); const float market = g != Good::Count && g != Good::Luxury ? clampf(c.price(g) / goodInfo(g).base, 0.5f, 2) : 1.0f, special = b.kind == B::Store ? 0.55f : 0.68f;
  const float v = worthOf(*t, day) * special * market / (1 + 0.3f * full); return std::min(v, std::max(0.0f, b.coin * 0.5f));
}
DeedResult Region::sellThing(int32_t id) {
  sync(); const std::string shut = shopRefusal(); if (!shut.empty()) return {false, shut}; const Thing* t = craft_->find(id); if (!t) return {false, "You don't have that."}; const float v = std::floor(offerFor(id)); Town& c = at(player_); const Id bid = c.L(c.P(c.player_).act.place).business; Business& b = c.B(bid); if (v < 1) return {false, "\"Not much I could do with that,\" they say."};
  const int32_t day = static_cast<int32_t>(now_ / kDay); const std::string name = thingName(*t, day); const Good g = goodOf(*t, b.kind); if (g != Good::Count) b.stock[static_cast<int>(g)] += g == Good::Bread || g == Good::Cloth ? t->size * 0.5f : 1.0f; b.coin -= v; c.houseOf(c.P(c.player_)).coin += v; const bool fine = finished(t->form) && t->work > 0.75f; takeFrom(*craft_, id, 1);
  bool had = false; for (Sale& s : craft_->sales) if (s.town == player_ && s.business == bid) { s.full = std::max(0.0f, s.full - static_cast<float>(day - s.day)) + 1; s.day = day; had = true; } if (!had) craft_->sales.push_back({static_cast<int16_t>(player_), bid, day, 1});
  if (fine && b.owner >= 0 && b.owner != c.player_) { Rel& r = c.rel(b.owner, c.player_); r.respect = clampf(r.respect + 3, -100, 100); } return {true, capital(name) + (fine ? " goes on the shelf where people can see it. " : " changes hands. ") + "You get " + coinText(v) + "."};
}

// ---------------------------------------------------------------- making

std::string Region::whyNotMake(Verb v, const std::vector<int32_t>& ids) const {
  if (player_ < 0) return "There is nobody to do it.";
  if (depths_->inside >= 0) return "Not down here.";
  if (wilds_->facing >= 0) return facingText();
  bool metal = v == Verb::Smelt || v == Verb::Quench; if (v == Verb::Hammer) { metal = ids.empty(); for (int32_t id : ids) { const Thing* t = craft_->find(id); if (t && t->form == F::Bar) metal = true; } }
  if (outside_) return hearthed(v) || (!metal && v != Verb::Weave) ? "" : metal ? "You need a forge for that." : "You need a loom for that.";
  const Town& c = town(player_); const Person& me = c.P(c.player_); const Place& pl = c.L(me.act.place); const bool fire = hearthed(v), loom = v == Verb::Weave; if (!fire && !loom && !metal) return "";
  if (fire && (pl.kind == B::Riverbank || pl.kind == B::Woods || pl.kind == B::Meadow || pl.kind == B::Field)) return c.weather().rain > 0.5f ? "Nothing will light in this rain. Find a roof with a fire under it." : "";
  if (metal ? !holds(pl, FurnKind::Anvil) : loom ? !holds(pl, FurnKind::Loom) : !holds(pl, FurnKind::Hearth) && !holds(pl, FurnKind::Oven) && !holds(pl, FurnKind::Anvil)) return metal ? "You need a forge. Go to a smithy." : loom ? "You need a loom. Go to a weaver's." : "You need a fire. Your own hearth will do, or a tavern's, or a bakery oven, or out by the river or the woods.";
  if (!pl.usable()) return "Nothing can be done here until it is mended.";
  if (pl.household >= 0 && pl.household != me.household) { bool friendly = false; for (Id i : pl.occupants) if (i != me.id && c.present(c.P(i), pl.id)) { const Rel* r = c.findRel(i, me.id); if (r && r->affection > 28) friendly = true; } return friendly ? "" : "This is somebody else's hearth."; }
  if (pl.business >= 0) { const Business& b = c.B(pl.business); if (b.owner == me.id || me.business == b.id) return ""; if (!b.open) return ""; bool here = false; for (Id i : b.staff) if (c.awakeHere(c.P(i), pl.id)) here = true; if (!here) return "There is nobody here to ask. Come back when they are working."; if (c.houseOf(me).coin < 2 && toll(v) > 0) return "They want 2 coins for the use of the fire."; }
  return "";
}
float Region::toll(Verb v) const {
  if (outside_ || (!hearthed(v) && v != Verb::Weave && v != Verb::Smelt && v != Verb::Hammer && v != Verb::Quench)) return 0;
  const Town& c = town(player_); const Person& me = c.P(c.player_); const Place& pl = c.L(me.act.place); if (pl.business < 0) return 0; const Business& b = c.B(pl.business); if (!b.open || b.civic || b.owner == me.id || me.business == b.id) return 0;
  for (Id i : b.staff) if (c.present(c.P(i), pl.id)) { const Rel* r = c.findRel(i, me.id); if (r && r->affection > 30) return 0; }
  return 2;
}

DeedResult Region::make(Verb v, const std::vector<int32_t>& ids, Form shape, Heat heat) {
  sync(); if (player_ < 0 || v >= Verb::Count || shape >= F::Count || heat > Heat::Fierce) return {false, ""}; if (ids.empty() || ids.size() > 8) return {false, ids.empty() ? "You need something to work on." : "That is more than two hands can manage at once."};
  const int32_t day = static_cast<int32_t>(now_ / kDay); Craft& w = *craft_; std::vector<Thing> in; for (int32_t id : ids) { if (id == 0) { in.push_back(rawThing(S::Water, day)); continue; } const Thing* t = w.find(id); if (!t) return {false, "You don't have that any more."}; if (std::count(ids.begin(), ids.end(), id) > t->count) return {false, "You don't have that many."}; in.push_back(*t); in.back().count = 1; }
  const std::string no = whyNotMake(v, ids); if (!no.empty()) return {false, no};
  Town& c = at(player_); const Id me = c.player_; const Id where = c.P(me).act.place; const BizKind trade = craftOf(v, in); float& skill = c.P(me).skill[static_cast<int>(trade)]; Rng dice; dice.s = w.dice; const float luck = dice.unit(), second = dice.unit(); Made m = workOn(v, in, shape, heat, skill, luck, day); if (!m.ok) return {false, m.text}; w.dice = dice.s;
  const float fee = toll(v); if (fee > 0) { c.houseOf(c.P(me)).coin -= fee; c.B(c.L(where).business).coin += fee; } for (int32_t id : ids) if (id != 0) takeFrom(w, id, 1);
  skill = std::min(100.0f, skill + (0.35f + 0.5f * std::min(3.0f, static_cast<float>(m.minutes) / 60.0f)) * (1 - skill / 105)); std::string text = m.text;
  if (m.thing.count > 0) {
    const std::string name = thingName(m.thing, day); addTo(w, m.thing); bool known = false; std::string plain = name; for (const char* a : {"masterly ", "fine ", "crude ", "spoiled "}) if (plain.rfind(a, 0) == 0) plain = plain.substr(std::string(a).size());
    if (m.thing.burnt < 0.4f) { for (Discovery& d : w.book) if (d.name == plain) { ++d.times; known = true; } if (!known && w.book.size() < 200) { w.book.push_back({plain, m.thing.how, 1}); text += " You have made " + plain + ". You haven't done that before."; } }
    if (finished(m.thing.form) && !outside_ && m.thing.work > 0.85f && beautyOf(m.thing, day) + weaponOf(m.thing, day) * 0.6f > 0.42f && day - w.praised > 20) { w.praised = day; const int32_t e = c.happen(Ev::Crafted, me, None, where, m.thing.work, 1); c.events_.back().tale = (several(m.thing) ? "" : name.find_first_of("aeiou") == 0 ? "an " : "a ") + name; c.noteLife(me, e); c.witness(e, where); }
  }
  if (m.flare) { Person& p = c.P(me); p.injury = clampf(p.injury + 0.14f, 0, 0.95f); text += " It takes the hair off your arm."; if (!outside_ && !c.L(where).outdoor && c.L(where).fire <= 0 && second < 0.2f) { c.ignite(where, me); text += " And then the curtains go, and the beam above them."; } }
  advance(m.minutes); watchPlayer(); return {true, text};
}

DeedResult Region::nameThing(int32_t id, const std::string& name) {
  for (Thing& t : craft_->things) if (t.id == id) { if (!finished(t.form) && !edible(t)) return {false, "It isn't anything yet."}; std::string s; for (char ch : name) if (static_cast<unsigned char>(ch) >= 32 && s.size() < 40) s += ch; if (t.count > 1 && !s.empty()) { Thing one = t; one.count = 1; one.name = s; --t.count; addTo(*craft_, one); } else t.name = s; return {true, s.empty() ? "It goes back to being what it is." : "From now on it is called " + s + "."}; }
  return {false, "You don't have that."};
}
DeedResult Region::dropThing(int32_t id) { if (!craft_->find(id)) return {false, "You don't have that."}; takeFrom(*craft_, id, 9999); return {true, "You leave it behind."}; }

// ---------------------------------------------------------------- using and giving

DeedResult Region::useThing(int32_t id) {
  sync(); if (player_ < 0) return {false, ""}; const Thing* found = craft_->find(id); if (!found) return {false, "You don't have that."}; const Thing t = *found; const int32_t day = static_cast<int32_t>(now_ / kDay); const Matter m = matterOf(t, day); Craft& w = *craft_; Person& me = at(player_).P(at(player_).player_); const std::string name = thingName(t, day);
  if (wielded(t.form)) { const bool had = w.wield == id; w.wield = had ? -1 : id; return {true, had ? "You put it away." : (weaponOf(t, day) < 0.25f ? "You take it in your hand. It is better than nothing." : weaponOf(t, day) < 0.7f ? "You take it in your hand. You feel braver than you did." : "You take it in your hand, and the weight of it settles, and you stand differently.")}; }
  if (worn(t.form)) { const bool had = w.wear == id; w.wear = had ? -1 : id; return {true, had ? "You take it off." : guardOf(t, day) > 0.4f ? "You put it on. It would take a good blow to get through that." : "You put it on."}; }
  if (t.form == F::Candle) { if (depths_->inside < 0) return {false, "Keep it for somewhere dark."}; depths_->light += static_cast<int>(50 * t.size * (0.6f + t.work * 0.6f)); takeFrom(w, id, 1); return {true, "You light it from the last of the torch. It burns small and steady."}; }
  if (t.form == F::Flute) { advance(20); Town& c = at(player_); Person& p = c.P(c.player_); p.joy = clampf(p.joy + 10, 0, 100); int heard = 0; if (!outside_ && depths_->inside < 0) for (Id i : c.L(p.act.place).occupants) if (i != p.id && c.awakeHere(c.P(i), p.act.place)) { ++heard; Person& q = c.P(i); q.joy = clampf(q.joy + 3 + 6 * t.work, 0, 100); Rel& r = c.rel(i, p.id); r.familiarity = clampf(r.familiarity + 2, 0, 100); r.affection = clampf(r.affection + (r.affection < 30 ? 2 * t.work : 0.0f), -100, 100); } return {true, heard ? "You play for a while. " + (heard == 1 ? std::string("Somebody stops") : std::to_string(heard) + " people stop") + " what they are doing to listen." : "You play for a while, to nobody."}; }
  const bool salve = !finished(t.form) && !edible(t) && (t.form == F::Paste || t.form == F::Powder) && m.heal > 0.08f; if (!edible(t) && !salve) return {false, finished(t.form) ? "It is good to have. There is nothing to be done with it on your own." : "It isn't anything yet."};
  const float taste = tasteOf(t, day), good = m.heal * std::min(3.0f, t.size) * 0.22f, bad = m.venom > 0.1f ? m.venom * std::min(2.0f, t.size) * 0.45f : 0.0f; takeFrom(w, id, 1); me.injury = clampf(me.injury * (1 - std::min(0.8f, good * 1.2f)) - good * 0.4f + bad, 0, 0.95f); me.illness = clampf(me.illness - good * 0.6f, 0, 1); std::string text;
  if (salve) text = "You rub it in. " + std::string(good > 0.12f ? "The ache goes out of it almost at once." : "It is cool, at least."); else { me.food = clampf(me.food + m.nourish * t.size * 22, 0, 100); me.joy = clampf(me.joy + taste * 14, 0, 100); me.mood = clampf(me.mood + taste * 6 + m.strong * 5, -100, 100); if (m.strong > 0.2f && depths_->inside < 0) me.social = clampf(me.social + 5, 0, 100);
    text = std::string(t.form == F::Liquid ? "You drink the " : "You eat the ") + name + ". " + (taste > 0.6f ? "You shut your eyes. You would walk a long way for that." : taste > 0.25f ? "It is good." : taste > -0.1f ? "It fills a hole." : taste > -0.5f ? "You get it down." : "You can taste it for an hour."); if (good > 0.1f) text += " You feel better for it."; if (m.strong > 0.4f) text += " The room is friendlier than it was."; if (m.calm > 0.35f) text += " Your shoulders come down from round your ears."; }
  if (bad > 0) text += bad > 0.25f ? " Then the cramps start, and the floor comes up to meet you. That was poison." : " Your stomach has something to say about it.";
  advance(10); return {true, text};
}

DeedResult Region::giveThing(int32_t id, Id who) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "There is nobody here."}; const Thing* found = craft_->find(id); if (!found) return {false, "You don't have that."}; Town& c = at(player_); const Id self = c.player_; if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == self || !c.P(who).alive || !c.P(who).inTown) return {false, "There is nobody to give it to."};
  if (c.outcast() && !c.P(who).visitor) return {false, c.P(who).given + " won't take anything from you."};
  if (c.asleep(c.P(who))) return {false, c.P(who).given + " is asleep."};
  const DeedResult near = c.approach(who); if (!near.ok) return near; sync(); found = craft_->find(id); if (!found || !c.P(who).inTown) return {false, "You have missed them."};
  const Thing t = *found; const int32_t day = static_cast<int32_t>(now_ / kDay); const Matter m = matterOf(t, day); Person& q = c.P(who); const std::string n = q.given, name = thingName(t, day), a = (several(t) || !t.name.empty() || !finished(t.form) ? std::string() : name.find_first_of("aeiou") == 0 ? "an " : "a ") + name; if (c.age(q) < 3) return {false, "They would only try to eat it."}; if (c.age(q) < 14 && (m.strong > 0.25f || wielded(t.form))) return {false, "They are too young for that."};
  const float was = c.findRel(who, self) ? c.findRel(who, self)->affection : 0; if (was < -45) return {false, n + " looks at it, and then at you, and doesn't take it."};
  std::string why; float v = c.delight(q, t, &why); int lately = 0; Craft& w = *craft_; for (const Kept& k : w.kept) if (k.soul == q.soul && day - k.day < 5) ++lately; const float often = 1 / (1 + 0.6f * static_cast<float>(lately)); takeFrom(w, id, 1);
  const float swing = v >= 0 ? (3 + 17 * v) * often : 5 * v; { Rel& r = c.rel(who, self); r.affection = clampf(r.affection + swing, -100, 100); r.trust = clampf(r.trust + (v > 0 ? 3 * often : 0.0f), -100, 100); r.respect = clampf(r.respect + (finished(t.form) ? t.work * 5 * often : 1.0f), -100, 100); r.familiarity = clampf(r.familiarity + 3, 0, 100); r.lastMetDay = c.today(); }
  std::string text = n + (v > 0.75f ? " can't find anything to say. Then: " : v > 0.45f ? " turns it over, and lights up. " : v > 0.15f ? " takes it, and smiles. " : v > -0.15f ? " takes it politely. " : " does their best with it. ") + "\"" + (why.empty() ? v > 0.6f ? "You made this? You? For me?" : v > 0.3f ? "That's kind of you. That's really kind." : v > -0.1f ? "Oh. Thank you." : "I'm sure it's very good for you." : why) + "\"";
  const Id place = c.P(self).act.place; int32_t e = -1;
  if (edible(t)) {
    q.food = clampf(q.food + m.nourish * t.size * 22, 0, 100); q.joy = clampf(q.joy + v * 16, 0, 100); const float good = m.heal * std::min(3.0f, t.size) * 0.22f; if (good > 0.05f) { const bool ill = q.illness > 0.05f || q.injury > 0.1f; q.illness = clampf(q.illness - good * 0.8f, 0, 1); q.injury = clampf(q.injury - good * 0.6f, 0, 1); if (ill) text += " There is colour in their face again."; }
    if (m.venom > 0.12f) { const float bad = m.venom * std::min(2.0f, t.size) * 0.5f; q.illness = clampf(std::max(q.illness, 0.05f) + bad, 0, 0.95f); q.health = std::max(5.0f, q.health - bad * 30); e = c.happen(Ev::Poisoned, self, who, place, m.venom, 2); c.events_.back().tale = name; c.noteLife(who, e); c.learn(c.P(who), e, self, None, 0, 1); c.witness(e, place); text += " Then they put it down, very carefully, and go grey. \"What did you put in this?\""; }
  }
  if (e < 0) { e = c.happen(Ev::Made, self, who, place, v, v > 0.45f ? 1 : 0); c.events_.back().tale = a; c.learn(c.P(who), e, self, None, 0, 0.9f); c.witness(e, place); if (v > 0.6f) c.noteLife(who, e); w.kept.push_back({c.P(who).soul, (several(t) || finished(t.form) ? "the " : "the memory of the ") + name, day, v}); if (w.kept.size() > 300) w.kept.erase(w.kept.begin()); }
  sync(); watchPlayer(); return {true, text};
}

bool Region::thingSound(const Thing& t) {
  const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; const auto text = [](const std::string& s) { return s.size() <= 400; };
  if (t.form >= F::Count || t.parts.empty() || t.parts.size() > 8 || t.count < 1 || t.count > 9999 || !ok(t.size, 0.01f, 100) || !ok(t.cooked, 0, 1) || !ok(t.burnt, 0, 1) || !ok(t.dry, 0, 1) || !ok(t.work, 0, 1) || !ok(t.edge, 0, 1) || !ok(t.temper, 0, 1) || !ok(t.polish, 0, 1) || !ok(t.fired, 0, 1) || t.made < -100000 || t.made > 10000000 || t.kept > 10000000 || t.kept < -1 || t.tint < -1 || t.tint > 0xffffff || t.charm < -1 || t.charm >= kSchools || t.charm == static_cast<int8_t>(School::Enchant) || t.charmed > 100 || !text(t.name) || !text(t.how)) return false;
  float sum = 0; for (const Part& p : t.parts) { if (p.stuff >= S::Count || !ok(p.share, 0, 1.01f)) return false; sum += p.share; } if (!ok(sum, 0.9f, 1.1f)) return false;
  return true;
}
bool Region::craftSound() const {
  const Craft& w = *craft_; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; }; const auto text = [](const std::string& s) { return s.size() <= 400; }; if (w.things.size() > 200 || w.book.size() > 400 || w.kept.size() > 1000 || w.sales.size() > 5000 || w.picked.size() > sights_->list.size() || !ok(w.forage, 0, 100) || w.next < 1) return false;
  for (const Thing& t : w.things) if (t.id < 1 || t.id >= w.next || !thingSound(t)) return false;
  for (const Discovery& d : w.book) if (!text(d.name) || !text(d.how)) return false;
  for (const Kept& k : w.kept) if (!text(k.what) || !ok(k.liked, -1, 1)) return false;
  for (const Sale& s : w.sales) if (s.town < 0 || s.town >= size() || s.business < 0 || s.business >= static_cast<Id>(town(s.town).businesses_.size()) || !ok(s.full, 0, 1000000)) return false;
  return true;
}

}  // namespace hz
