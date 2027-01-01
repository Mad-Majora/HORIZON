// Materials and what can be done to them. Nothing here knows about towns or people, and nothing here is a recipe:
// an action looks at properties, changes them, and only then is the result given a name.
#include "horizon/matter.h"
#include "horizon/magic.h"
#include <algorithm>
#include <cmath>

namespace hz {
namespace {
constexpr size_t ix(int i) { return static_cast<size_t>(i); }
using S = Stuff; using F = Form;
struct Row { const char* name; Matter m; };
Matter M(void (*set)(Matter&)) { Matter m; set(m); return m; }
#define HZ_M(...) M([](Matter& x) { __VA_ARGS__; })

const Row* table() {
  static const Row t[kStuffs] = {
    {"water", HZ_M(x.water = 1; x.worth = 0; x.colour = 0x6f9fb0)},
    {"barley", HZ_M(x.nourish = 0.8f; x.raw = 0.8f; x.stick = 0.5f; x.savour = 0.15f; x.sweet = 0.15f; x.hard = 0.15f; x.keep = 400; x.worth = 1; x.burn = 0.3f; x.colour = 0xd0ab62)},
    {"turnip", HZ_M(x.nourish = 0.4f; x.raw = 0.4f; x.savour = 0.2f; x.sweet = 0.1f; x.water = 0.5f; x.keep = 60; x.worth = 1; x.colour = 0xd8c3cf)},
    {"apple", HZ_M(x.nourish = 0.3f; x.sweet = 0.5f; x.sour = 0.3f; x.water = 0.5f; x.scent = 0.2f; x.keep = 50; x.worth = 1; x.colour = 0xb8483a)},
    {"berries", HZ_M(x.nourish = 0.2f; x.sweet = 0.55f; x.sour = 0.4f; x.water = 0.5f; x.dye = 0.4f; x.keep = 4; x.worth = 1; x.colour = 0x6d2f57)},
    {"hazelnuts", HZ_M(x.nourish = 0.8f; x.savour = 0.35f; x.sweet = 0.15f; x.hard = 0.2f; x.burn = 0.4f; x.keep = 200; x.worth = 1.5f; x.colour = 0x9b6a3c)},
    {"honey", HZ_M(x.nourish = 0.7f; x.sweet = 1; x.scent = 0.4f; x.stick = 0.5f; x.heal = 0.12f; x.keep = 3000; x.worth = 4; x.colour = 0xe0a437)},
    {"milk", HZ_M(x.nourish = 0.45f; x.sweet = 0.15f; x.savour = 0.15f; x.water = 0.8f; x.keep = 2; x.worth = 1; x.colour = 0xf1ebdc)},
    {"egg", HZ_M(x.nourish = 0.7f; x.raw = 0.6f; x.savour = 0.4f; x.stick = 0.5f; x.water = 0.3f; x.keep = 20; x.worth = 1; x.colour = 0xe9d3a4)},
    {"meat", HZ_M(x.nourish = 1; x.raw = 0.9f; x.savour = 0.7f; x.venom = 0.08f; x.tame = 1; x.water = 0.4f; x.keep = 3; x.worth = 5; x.colour = 0x8f3f36)},
    {"fat", HZ_M(x.nourish = 0.9f; x.raw = 0.7f; x.savour = 0.35f; x.burn = 0.9f; x.melt = 45; x.stick = 0.2f; x.keep = 40; x.worth = 2; x.colour = 0xe8dcc0)},
    {"fish", HZ_M(x.nourish = 0.8f; x.raw = 0.7f; x.savour = 0.6f; x.salt = 0.04f; x.venom = 0.08f; x.tame = 1; x.water = 0.4f; x.keep = 2; x.worth = 4; x.colour = 0x8fa3a6)},
    {"mussels", HZ_M(x.nourish = 0.6f; x.raw = 0.6f; x.savour = 0.6f; x.salt = 0.1f; x.venom = 0.12f; x.tame = 1; x.water = 0.4f; x.keep = 1.5f; x.worth = 2; x.colour = 0x3d4358)},
    {"mushrooms", HZ_M(x.nourish = 0.35f; x.raw = 0.4f; x.savour = 0.75f; x.water = 0.4f; x.keep = 5; x.worth = 2; x.colour = 0xb59a78)},
    {"redcap mushrooms", HZ_M(x.nourish = 0.2f; x.raw = 0.4f; x.savour = 0.6f; x.venom = 0.75f; x.tame = 0.45f; x.dye = 0.3f; x.water = 0.4f; x.keep = 5; x.worth = 1; x.colour = 0xc4372c)},
    {"salt", HZ_M(x.salt = 1; x.hard = 0.2f; x.melt = 800; x.worth = 2; x.colour = 0xf2f0ea)},
    {"thyme", HZ_M(x.savour = 0.45f; x.bitter = 0.1f; x.scent = 0.8f; x.heal = 0.2f; x.burn = 0.5f; x.keep = 12; x.worth = 1; x.colour = 0x6f8553)},
    {"mint", HZ_M(x.sweet = 0.15f; x.scent = 0.9f; x.calm = 0.2f; x.heal = 0.12f; x.burn = 0.4f; x.keep = 8; x.worth = 1; x.colour = 0x5fa06a)},
    {"nettles", HZ_M(x.nourish = 0.25f; x.raw = 1; x.savour = 0.3f; x.fibre = 0.5f; x.heal = 0.15f; x.venom = 0.1f; x.tame = 1; x.keep = 6; x.worth = 0.5f; x.colour = 0x4b7a45)},
    {"yarrow", HZ_M(x.bitter = 0.4f; x.scent = 0.3f; x.heal = 0.75f; x.burn = 0.5f; x.keep = 15; x.worth = 2; x.colour = 0xe6e2cf)},
    {"willow bark", HZ_M(x.bitter = 0.7f; x.heal = 0.6f; x.calm = 0.2f; x.fibre = 0.3f; x.tan = 0.4f; x.burn = 0.6f; x.keep = 200; x.worth = 2; x.colour = 0x8c7a55)},
    {"poppy", HZ_M(x.bitter = 0.5f; x.calm = 0.95f; x.venom = 0.3f; x.dye = 0.3f; x.burn = 0.4f; x.keep = 60; x.worth = 3; x.colour = 0xd2503f)},
    {"nightshade", HZ_M(x.sweet = 0.25f; x.calm = 0.3f; x.venom = 1; x.tame = 0.1f; x.dye = 0.4f; x.keep = 10; x.worth = 2; x.colour = 0x2f2340)},
    {"madder root", HZ_M(x.bitter = 0.4f; x.dye = 1; x.keep = 200; x.worth = 2; x.colour = 0xa8322d)},
    {"woad", HZ_M(x.bitter = 0.6f; x.dye = 1; x.keep = 60; x.worth = 2; x.colour = 0x2f5588)},
    {"weld", HZ_M(x.bitter = 0.5f; x.dye = 1; x.keep = 60; x.worth = 2; x.colour = 0xd9b62f)},
    {"oak", HZ_M(x.hard = 0.45f; x.tough = 0.65f; x.burn = 0.7f; x.tan = 0.8f; x.bitter = 0.7f; x.worth = 1.5f; x.colour = 0x8a6238)},
    {"pine", HZ_M(x.hard = 0.3f; x.tough = 0.5f; x.burn = 0.85f; x.scent = 0.4f; x.bitter = 0.6f; x.worth = 1; x.colour = 0xc79d63)},
    {"yew", HZ_M(x.hard = 0.45f; x.tough = 0.95f; x.burn = 0.6f; x.venom = 0.7f; x.bitter = 0.8f; x.worth = 3; x.colour = 0xa4552e)},
    {"reeds", HZ_M(x.hard = 0.15f; x.tough = 0.3f; x.burn = 0.7f; x.fibre = 0.3f; x.worth = 0.5f; x.colour = 0xb8ab6a)},
    {"flax", HZ_M(x.tough = 0.55f; x.fibre = 0.95f; x.burn = 0.7f; x.worth = 2; x.colour = 0xcdc19a)},
    {"wool", HZ_M(x.tough = 0.45f; x.fibre = 1; x.burn = 0.2f; x.worth = 4; x.colour = 0xe6dfcf)},
    {"hide", HZ_M(x.tough = 0.7f; x.hard = 0.1f; x.stick = 0.4f; x.nourish = 0.1f; x.raw = 1; x.water = 0.2f; x.keep = 6; x.worth = 5; x.colour = 0x9c7650)},
    {"feathers", HZ_M(x.fibre = 0.15f; x.burn = 0.3f; x.lustre = 0.25f; x.worth = 0.5f; x.colour = 0xdad6cc)},
    {"bone", HZ_M(x.hard = 0.55f; x.tough = 0.4f; x.stick = 0.5f; x.savour = 0.25f; x.nourish = 0.1f; x.worth = 0.5f; x.colour = 0xe4dac0)},
    {"antler", HZ_M(x.hard = 0.55f; x.tough = 0.7f; x.stick = 0.4f; x.lustre = 0.2f; x.worth = 2; x.colour = 0xa58a66)},
    {"pine resin", HZ_M(x.burn = 1; x.melt = 90; x.stick = 1; x.scent = 0.7f; x.bitter = 0.6f; x.heal = 0.15f; x.worth = 2; x.colour = 0xc98a2b)},
    {"beeswax", HZ_M(x.burn = 0.9f; x.melt = 63; x.stick = 0.4f; x.scent = 0.4f; x.worth = 4; x.colour = 0xd9b14c)},
    {"clay", HZ_M(x.hard = 0.05f; x.stick = 0.7f; x.water = 0.2f; x.worth = 0.5f; x.colour = 0x9a6a4e)},
    {"sand", HZ_M(x.hard = 0.7f; x.melt = 1700; x.worth = 0.2f; x.colour = 0xdcc996)},
    {"flint", HZ_M(x.hard = 0.85f; x.tough = 0.15f; x.melt = 1700; x.worth = 0.5f; x.colour = 0x4c4b4d)},
    {"stone", HZ_M(x.hard = 0.7f; x.tough = 0.3f; x.worth = 0.3f; x.colour = 0x8a8a84)},
    {"chalk", HZ_M(x.hard = 0.15f; x.worth = 0.3f; x.colour = 0xf0eee6)},
    {"coal", HZ_M(x.hard = 0.2f; x.burn = 0.95f; x.worth = 1; x.colour = 0x26262a)},
    {"charcoal", HZ_M(x.hard = 0.1f; x.burn = 1; x.worth = 1; x.colour = 0x2f2c2a)},
    {"ash", HZ_M(x.bitter = 0.8f; x.salt = 0.2f; x.worth = 0.2f; x.colour = 0xa8a49c)},
    {"iron ore", HZ_M(x.hard = 0.6f; x.tough = 0.3f; x.melt = 1200; x.metal = 0.5f; x.worth = 4; x.colour = 0x7a4a38)},
    {"copper ore", HZ_M(x.hard = 0.45f; x.tough = 0.3f; x.melt = 1080; x.metal = 0.5f; x.worth = 4; x.colour = 0x4f8a72)},
    {"tin ore", HZ_M(x.hard = 0.4f; x.tough = 0.3f; x.melt = 700; x.metal = 0.5f; x.worth = 5; x.colour = 0x55504c)},
    {"silver ore", HZ_M(x.hard = 0.4f; x.tough = 0.3f; x.melt = 960; x.metal = 0.4f; x.lustre = 0.4f; x.worth = 18; x.colour = 0x8f9296)},
    {"star iron", HZ_M(x.hard = 0.7f; x.tough = 0.6f; x.melt = 1420; x.metal = 0.9f; x.lustre = 0.5f; x.worth = 60; x.colour = 0x3f4658)},
    {"wood agate", HZ_M(x.hard = 0.8f; x.tough = 0.45f; x.lustre = 0.8f; x.worth = 35; x.colour = 0xb5653a)},
    {"rainbow salt", HZ_M(x.salt = 0.7f; x.savour = 0.6f; x.sweet = 0.15f; x.heal = 0.4f; x.lustre = 0.4f; x.melt = 800; x.worth = 20; x.colour = 0xe58fa0)},
    {"old amber", HZ_M(x.hard = 0.35f; x.tough = 0.3f; x.burn = 0.8f; x.melt = 300; x.lustre = 0.9f; x.scent = 0.8f; x.calm = 0.3f; x.worth = 40; x.colour = 0xe08a24)},
    {"great bone", HZ_M(x.hard = 0.75f; x.tough = 0.85f; x.lustre = 0.45f; x.worth = 35; x.colour = 0xf0e6cc)},
    {"falls moss", HZ_M(x.heal = 1; x.calm = 0.4f; x.scent = 0.4f; x.bitter = 0.1f; x.fibre = 0.2f; x.dye = 0.5f; x.keep = 40; x.worth = 25; x.colour = 0x3fae8a)},
    {"sea silk", HZ_M(x.fibre = 1; x.tough = 0.95f; x.lustre = 0.85f; x.worth = 40; x.colour = 0xd8a94a)},
    {"horn crystal", HZ_M(x.hard = 0.95f; x.tough = 0.25f; x.lustre = 1; x.worth = 45; x.colour = 0xbfe3ee)}};
  return t;
}
#undef HZ_M

constexpr float Matter::* kField[] = {&Matter::hard, &Matter::tough, &Matter::burn, &Matter::metal, &Matter::sweet, &Matter::salt, &Matter::sour, &Matter::bitter, &Matter::savour, &Matter::nourish, &Matter::water,
  &Matter::heal, &Matter::calm, &Matter::venom, &Matter::tame, &Matter::raw, &Matter::scent, &Matter::fibre, &Matter::stick, &Matter::tan, &Matter::dye, &Matter::lustre, &Matter::worth};

float unit(float v) { return clampf(v, 0, 1); }
bool foodForm(F f) { return !finished(f) && f != F::Bar && f != F::Glass && f != F::Thread && f != F::Cloth; }
float shareOf(const Thing& t, S s) { for (const Part& p : t.parts) if (p.stuff == s) return p.share; return 0; }
uint32_t blend(uint32_t a, uint32_t b, float k) { uint32_t out = 0; for (int s = 0; s <= 16; s += 8) { const float x = static_cast<float>((a >> s) & 255), y = static_cast<float>((b >> s) & 255); out |= static_cast<uint32_t>(clampf(x + (y - x) * k, 0, 255) + 0.5f) << s; } return out; }
bool woody(S s) { return s == S::Oak || s == S::Pine || s == S::Yew || s == S::Reed; }
bool metalStuff(S s) { return s == S::IronOre || s == S::CopperOre || s == S::TinOre || s == S::SilverOre || s == S::StarIron; }

// Largest first, no more than six, adding up to one.
void tidy(std::vector<Part>& p) {
  std::vector<Part> o; for (const Part& a : p) { bool had = false; for (Part& b : o) if (b.stuff == a.stuff) { b.share += a.share; had = true; } if (!had) o.push_back(a); }
  std::stable_sort(o.begin(), o.end(), [](const Part& a, const Part& b) { return a.share > b.share; }); if (o.size() > 6) o.resize(6);
  float sum = 0; for (const Part& a : o) sum += a.share; if (sum <= 0) { p = {{S::Water, 1}}; return; } for (Part& a : o) a.share /= sum; p = o;
}
std::string join(const std::vector<std::string>& l) { std::string s; for (size_t i = 0; i < l.size(); ++i) s += (i == 0 ? "" : i + 1 == l.size() ? " and " : ", ") + l[i]; return s; }
std::string capital(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }

// How it is said in front of something else: "mushroom broth", "berry wine".
std::string plainly(S s) { switch (s) { case S::Berries: return "berry"; case S::Nuts: return "hazelnut"; case S::Mussels: return "mussel"; case S::Mushroom: return "mushroom"; case S::Redcap: return "redcap"; case S::Nettle: return "nettle"; case S::Willow: return "willow"; case S::Madder: return "madder"; case S::Reed: return "reed"; case S::Feather: return "feather"; default: return stuffName(s); } }
std::string aForm(F f) { return f == F::Beads || f == F::Boots ? formName(f) : std::string(f == F::Axe ? "an " : "a ") + formName(f); }

// What a bar is called: "steel", "bronze", "star iron".
std::string alloy(const Thing& t) {
  S top = S::Water, next = S::Water; float a = 0, b = 0, carbon = shareOf(t, S::Charcoal) + shareOf(t, S::Coal);
  for (const Part& p : t.parts) if (metalStuff(p.stuff)) { if (p.share > a) { next = top; b = a; top = p.stuff; a = p.share; } else if (p.share > b) { next = p.stuff; b = p.share; } }
  const auto plain = [](S s) { return std::string(s == S::IronOre ? "iron" : s == S::CopperOre ? "copper" : s == S::TinOre ? "tin" : s == S::SilverOre ? "silver" : s == S::StarIron ? "star iron" : "slag"); };
  if (top == S::CopperOre && next == S::TinOre && b > 0.05f) return "bronze";
  if (b > 0.12f * a && b > 0.05f) return plain(top) + " and " + plain(next);
  if (carbon > 0.1f && (top == S::IronOre || top == S::StarIron)) return top == S::IronOre ? "cast iron" : "brittle star iron";
  return top == S::IronOre && carbon > 0.02f ? "steel" : top == S::StarIron && carbon > 0.02f ? "star steel" : plain(top);
}
// The word that goes in front of an object: "oak", "earthenware", "bone", "wool and sea silk".
std::string madeOf(const Thing& t) {
  for (const Part& p : t.parts) if (metalStuff(p.stuff) && p.share > 0.25f) return alloy(t);
  if (shareOf(t, S::Sand) > 0.3f && t.fired > 0) return "glass";
  if (t.leather) return "leather";
  const S a = t.parts[0].stuff; if (a == S::Clay) return t.fired > 0.4f ? "earthenware" : "unfired clay";
  if (t.form == F::Cloth || worn(t.form)) { std::vector<std::string> l; for (const Part& p : t.parts) if (l.size() < 2 && p.share > 0.25f) l.push_back(p.stuff == S::Flax ? "linen" : stuffName(p.stuff)); return join(l); }
  return stuffName(a);
}
}  // namespace

const Matter& matterOf(Stuff s) { return table()[static_cast<int>(s)].m; }
const char* stuffName(Stuff s) { return table()[static_cast<int>(s)].name; }
const char* formName(Form f) { static const char* const n[] = {"raw", "pieces", "powder", "paste", "liquid", "cooked", "loaf", "bar", "glass", "thread", "cloth", "knife", "sword", "axe", "pot", "ring", "breastplate", "spoon", "bowl", "figure", "handle", "bow", "beads", "jar", "candle", "cloak", "shirt", "boots", "flute"}; return n[static_cast<int>(f)]; }
const char* verbName(Verb v) { static const char* const n[] = {"Cut up", "Grind", "Mix", "Shape", "Carve", "Boil", "Bake", "Dry", "Put away", "Smelt", "Hammer", "Quench", "Sharpen", "Spin", "Weave", "Sew", "Join", "Polish"}; return n[static_cast<int>(v)]; }

namespace {
Matter mixture(const Thing& t) {
  Matter m; for (float Matter::* f : kField) m.*f = 0;
  float r = 0, g = 0, b = 0, w = 0, rate = 0;
  for (const Part& p : t.parts) {
    const Matter& s = matterOf(p.stuff); for (float Matter::* f : kField) m.*f += s.*f * p.share; m.venom -= s.venom * p.share * s.tame * t.cooked;
    const float k = p.share * (p.stuff == S::Water ? 0.15f : s.dye > 0.8f ? 3.0f : 1.0f); r += static_cast<float>(s.colour >> 16 & 255) * k; g += static_cast<float>(s.colour >> 8 & 255) * k; b += static_cast<float>(s.colour & 255) * k; w += k; rate += p.share / std::max(1.0f, s.keep);
    m.melt = std::max(m.melt, s.melt * (p.share > 0.15f ? 1.0f : 0.0f));
  }
  if (w > 0) m.colour = static_cast<uint32_t>(r / w) << 16 | static_cast<uint32_t>(g / w) << 8 | static_cast<uint32_t>(b / w);
  // salt, sugar, drink and smoke all keep things; so does being cooked, and being dry above all
  m.keep = 1 / std::max(0.00002f, rate); return m;
}
float strength(const Thing& t, const Matter& m, int32_t today) { return t.kept < 0 || t.form != F::Liquid ? 0.0f : unit(std::min(m.sweet * 2.2f, static_cast<float>(today - t.kept) * 0.055f)); }  // what is left to its own devices long enough
}  // namespace

float rot(const Thing& t, int32_t today) {
  if (t.form >= F::Bar) return 0;
  const Matter m = mixture(t); if (m.keep > 5000) return 0;
  float k = m.keep; k *= 1 + 12 * std::min(0.25f, m.salt) * (m.salt > 0.05f ? 1.0f : 0.0f) * 2; k *= 1 + t.cooked * 0.8f + t.dry * 9; if (m.sweet > 0.6f) k *= 6; k *= 1 + strength(t, m, today) * 40;
  if (t.kept >= 0 && t.form == F::Liquid && m.sweet > 0.1f) k = std::max(k, 60.0f);
  return static_cast<float>(std::max(0, today - t.made)) / std::max(0.5f, k);
}

Matter matterOf(const Thing& t, int32_t today) {
  Matter m = mixture(t); const float c = t.cooked, b = t.burnt, old = rot(t, today), s = strength(t, m, today);
  m.raw *= 1 - c; if (t.form == F::Powder) m.raw *= 0.8f; m.bitter = unit(m.bitter * (1 - 0.25f * c) + b * 0.7f); m.nourish *= 1 - 0.7f * b; m.savour = m.savour * (1 + 0.35f * c) * (1 - 0.6f * b); m.sweet *= (1 - 0.6f * b) * (1 - 0.75f * s); m.scent *= 1 - 0.4f * b; m.heal *= (1 - 0.6f * b) * (t.form == F::Liquid || t.form == F::Paste || t.form == F::Powder ? 1.35f : 0.8f);
  m.strong = s; m.calm = unit(m.calm + s * 0.4f); if (t.kept >= 0 && s > 0.3f && today - t.kept > 80) m.sour = unit(m.sour + static_cast<float>(today - t.kept - 80) * 0.01f);
  if (old > 1) { m.venom = unit(m.venom + std::min(0.7f, (old - 1) * 0.4f)); m.savour *= 0.4f; m.scent = 0; m.bitter = unit(m.bitter + 0.2f); }
  if (t.dry > 0) { m.water *= 1 - t.dry; m.burn = unit(m.burn + 0.15f * t.dry); }
  float metal = 0, carbon = 0, squares = 0; for (const Part& p : t.parts) { if (metalStuff(p.stuff)) { metal += p.share; squares += p.share * p.share; } else if (p.stuff == S::Charcoal || p.stuff == S::Coal) carbon += p.share; }
  if (t.fired > 0 && metal > 0.4f) {   // the ore's stone is gone
    float h = 0, g = 0; for (const Part& p : t.parts) if (metalStuff(p.stuff)) { h += p.share * (p.stuff == S::IronOre ? 0.52f : p.stuff == S::StarIron ? 0.72f : p.stuff == S::CopperOre ? 0.35f : p.stuff == S::SilverOre ? 0.32f : 0.15f); g += p.share * (p.stuff == S::StarIron ? 0.95f : p.stuff == S::TinOre ? 0.5f : 0.85f); }
    h /= metal; g /= metal; const float mixed = 1 - squares / (metal * metal); m.hard = h + mixed * 0.85f * (mixed < 0.4f ? 1.0f : 0.7f) + std::min(carbon, 0.07f) * 3.2f; m.tough = g - std::max(0.0f, carbon - 0.06f) * 7 - std::max(0.0f, mixed - 0.3f) * 1.2f; m.lustre = unit(m.lustre * 1.4f + 0.3f); m.colour = blend(m.colour, 0xb9bec4, metal > 0.6f && shareOf(t, S::CopperOre) < 0.4f ? 0.75f : 0.0f); if (shareOf(t, S::CopperOre) >= 0.4f) m.colour = 0xc07a45; m.burn = 0; m.metal = 1;
  } else if (t.fired > 0) { m.hard = unit(m.hard + 0.5f * t.fired); m.tough = unit(m.tough + 0.1f); m.stick = 0; m.water = 0; if (shareOf(t, S::Sand) > 0.3f) { m.lustre = 0.85f; m.tough = 0.12f; m.colour = blend(0x9fc6b8, m.colour, 0.25f); } }
  if (t.leather) { m.tough = 0.9f; m.hard = 0.3f; m.raw = 0; m.stick = 0; m.keep = 9999; m.colour = blend(m.colour, 0x5e3a20, 0.55f); }
  m.hard = unit(m.hard * (1 + 0.28f * t.temper)); m.tough = unit(m.tough * (1 - 0.22f * t.temper)); m.lustre = unit(m.lustre + t.polish * 0.3f * (0.4f + m.hard));
  if (c > 0 && !t.fired && foodForm(t.form)) m.colour = blend(m.colour, 0x7a4a24, 0.35f * c);
  if (b > 0) m.colour = blend(m.colour, 0x1e1a18, 0.8f * b);
  if (t.tint >= 0) m.colour = blend(m.colour, static_cast<uint32_t>(t.tint), 0.85f);
  return m;
}
uint32_t thingColour(const Thing& t, int32_t today) { return matterOf(t, today).colour; }

bool edible(const Thing& t) {
  if (!foodForm(t.form)) return false;
  float no = 0; for (const Part& p : t.parts) { const S s = p.stuff; if (woody(s) || (s >= S::Flax && s <= S::Hide) || s == S::Feather || s == S::Antler || (s == S::Bone && t.form != F::Liquid) || (s >= S::Clay && s != S::RainbowSalt && s != S::FallsMoss) || s == S::Beeswax || s == S::Resin) no += p.share; } return no < 0.22f && t.fired <= 0;
}
float tasteOf(const Thing& t, int32_t today) {
  const Matter m = matterOf(t, today); int kinds = 0; for (const Part& p : t.parts) if (p.stuff != S::Water && p.share > 0.03f) ++kinds;
  const float thin = std::max(0.25f, 1 - m.water), salty = std::min(m.salt / thin, 0.12f) * 2.4f - std::max(0.0f, m.salt / thin - 0.2f) * 3.5f;
  float v = m.savour * 0.72f + m.sweet * 0.68f + salty + m.scent * 0.35f + m.nourish * 0.15f + std::min(m.sour, m.sweet * 1.2f) * 0.3f - std::max(0.0f, m.sour - m.sweet * 1.2f) * 0.6f - m.bitter * 0.95f - m.raw * 0.7f - m.strong * 0.05f + m.strong * m.scent * 0.3f + static_cast<float>(std::min(4, kinds) - 1) * 0.07f - 0.12f;
  if (rot(t, today) > 1) v -= 0.9f;
  return clampf(v * 1.15f * (0.75f + 0.45f * t.work), -1, 1);
}
float weaponOf(const Thing& t, int32_t today) {
  if (!wielded(t.form)) return 0;
  const Matter m = matterOf(t, today);
  if (t.form == F::Bow) return t.strung ? 0.2f + 0.85f * m.tough * (0.5f + 0.5f * t.work) : 0.05f;
  const float reach = t.form == F::Sword ? 1.55f : t.form == F::Axe ? 1.35f : 0.7f; return reach * (0.15f + 0.85f * t.edge) * (0.2f + 0.9f * m.hard) * (0.35f + 0.65f * m.tough) * (0.55f + 0.45f * t.work) * (t.form == F::Knife || t.hafted ? 1.0f : 0.6f);
}
float guardOf(const Thing& t, int32_t today) { if (!worn(t.form)) return 0; const Matter m = matterOf(t, today); return unit(t.form == F::Plate ? (0.3f + 0.7f * m.hard) * (0.3f + 0.7f * m.tough) * (0.6f + 0.4f * t.work) : (t.leather ? 0.42f : 0.14f) * (0.6f + 0.4f * t.work) * (t.form == F::Boots ? 0.4f : 1.0f)); }
float beautyOf(const Thing& t, int32_t today) {
  if (!finished(t.form) && t.form != F::Cloth && t.form != F::Glass) return 0;
  const Matter m = matterOf(t, today); float gem = 0; for (const Part& p : t.parts) gem = std::max(gem, matterOf(p.stuff).lustre * std::min(1.0f, p.share * 6));
  return unit((0.1f + 0.4f * m.lustre + 0.25f * gem + (t.tint >= 0 ? 0.16f : 0.0f) + (t.form == F::Figure || t.form == F::Ring || t.form == F::Beads ? 0.12f : 0.0f)) * (0.45f + 0.85f * t.work));
}
float worthOf(const Thing& t, int32_t today) {
  const Matter m = matterOf(t, today); float v = std::max(0.1f, m.worth) * t.size; if (rot(t, today) > 1) return 0.1f;
  if (!finished(t.form)) { const bool eats = edible(t); if (eats && t.form != F::Raw) v = v * 1.15f + t.size * (0.8f * std::max(0.0f, tasteOf(t, today)) + m.heal * 3.2f + m.strong * 1.2f) * (0.5f + t.work); else if (t.form != F::Raw) v *= 1.2f + 0.9f * t.work; return v; }
  const float w = weaponOf(t, today), b = beautyOf(t, today); const float use = w * std::sqrt(w) * 75 + guardOf(t, today) * 80 + b * b * 60 + (shareOf(t, S::Clay) > 0.4f && t.fired < 0.4f ? 0.0f : t.form == F::Pot || t.form == F::Jar || t.form == F::Bowl ? 5.0f : t.form == F::Boots || t.form == F::Cloak || t.form == F::Shirt ? 22.0f : t.form == F::Flute ? 9.0f : 1.5f) * (0.4f + t.work);
  return v * 1.2f + use;
}

std::string thingName(const Thing& t, int32_t today) {
  if (!t.name.empty()) return t.name;
  if (t.parts.empty()) return "nothing";
  const Matter m = matterOf(t, today); std::vector<std::string> l; S top = S::Water, side = S::Water; for (const Part& p : t.parts) if (p.stuff != S::Water && p.stuff != S::Salt && p.stuff != S::Ash && p.share > 0.05f) { if (top == S::Water) top = p.stuff; else if (side == S::Water) side = p.stuff; if (l.size() < 2) l.push_back(t.form == F::Raw || t.form == F::Pieces || t.form == F::Cooked ? std::string(stuffName(p.stuff)) : plainly(p.stuff)); }
  if (l.empty()) l.push_back(stuffName(t.parts[0].stuff));
  const std::string both = join(l), one = l[0], bad = t.burnt > 0.5f ? "burnt " : rot(t, today) > 1 ? "spoiled " : "", how = t.work > 0.93f ? "masterly " : t.work > 0.75f ? "fine " : t.work < 0.25f ? "crude " : "", dry = t.dry > 0.5f ? "dried " : "", salted = m.salt > 0.08f && matterOf(top).salt < 0.05f && top != S::Water ? "salted " : "";
  switch (t.form) {
    case F::Raw: return (rot(t, today) > 1 ? "spoiled " : t.burnt > 0.5f ? "burnt " : dry + salted) + (t.leather ? "leather" : both);
    case F::Pieces: return (bad.empty() ? dry + salted : bad) + (t.parts.size() > 1 && side != S::Water ? "mixed " : "chopped ") + both;
    case F::Powder: return bad + (top == S::Barley && matterOf(side).worth == 0 ? "barley flour" : top == S::Barley ? both + " flour" : top == S::Water ? std::string(stuffName(t.parts[0].stuff)) : "ground " + both);
    case F::Paste: return bad + (shareOf(t, S::Clay) > 0.5f ? "worked clay" : shareOf(t, S::Hide) + shareOf(t, S::Bone) + shareOf(t, S::Antler) + shareOf(t, S::GreatBone) > 0.4f ? "glue" : m.melt > 0 && m.melt < 400 && m.heal > 0.1f ? [&] { S best = top; for (const Part& p : t.parts) if (matterOf(p.stuff).heal * std::min(p.share, 0.3f) > matterOf(best).heal * std::min(shareOf(t, best), 0.3f)) best = p.stuff; return plainly(best); }() + " salve" : m.nourish > 0.3f && m.stick > 0.2f && t.cooked < 0.3f ? both + " dough" : m.sweet > 0.4f ? both + " jam" : both + " paste");
    case F::Liquid: if (top == S::Water) return m.salt > 0.05f ? "salt water" : t.kept >= 0 ? "old water" : "water";
      if (m.strong > 0.2f) return bad + (top == S::Honey ? (side == S::Water ? "mead" : plainly(side) + " mead") : top == S::Apple ? "cider" : top == S::Barley ? "barley beer" : top == S::Berries ? "berry wine" : both + " wine");
      if (m.water < 0.2f) return bad + "melted " + both;
      if (t.cooked < 0.3f && m.nourish + m.savour < 0.4f) return bad + (m.dye > 0.25f && m.sweet < 0.1f ? both + " dye" : both + " water");
      return bad + (m.sweet > 0.2f ? both + " cordial" : m.dye > 0.25f && m.nourish < 0.15f && m.heal < 0.15f ? both + " dye" : m.savour > 0.14f && m.nourish > 0.09f ? both + (m.nourish > 0.3f ? " stew" : " broth") : m.nourish > 0.2f && top == S::Milk ? "warm milk" : m.nourish > 0.12f && m.sweet < 0.2f ? both + " porridge" : m.heal + m.calm + m.scent > 0.1f ? both + " tea" : both + " brew");
    case F::Cooked: return (bad.empty() ? salted + "roast " : bad) + both;
    case F::Loaf: return (bad.empty() && t.cooked < 0.3f ? "unbaked " : bad) + (m.sweet > 0.22f ? (top == S::Barley && side != S::Water ? plainly(side) : both) + " cake" : top == S::Barley && side == S::Water ? "barley bread" : both + (m.stick > 0.2f && shareOf(t, S::Barley) > 0.4f ? " bread" : " loaf"));
    case F::Bar: return alloy(t); case F::Glass: return t.tint >= 0 || side != S::Water ? "coloured glass" : "glass"; case F::Thread: return madeOf(t) == "flax" ? "linen thread" : one + " thread"; case F::Cloth: return how + (t.tint >= 0 ? "dyed " : "") + madeOf(t) + (t.leather ? "" : " cloth");
    default: break;
  }
  std::string gem; for (const Part& p : t.parts) { const Matter& s = matterOf(p.stuff); if (p.stuff != t.parts[0].stuff && s.lustre > 0.6f && !metalStuff(p.stuff) && s.fibre < 0.5f && gem.empty()) gem = std::string(" set with ") + stuffName(p.stuff); }
  return how + (t.tint >= 0 && worn(t.form) ? "dyed " : "") + madeOf(t) + " " + formName(t.form) + gem;
}

std::string thingText(const Thing& t, int32_t today) {
  const Matter m = matterOf(t, today); std::vector<std::string> l; const float old = rot(t, today); const auto say = [&](bool yes, const char* s) { if (yes && l.size() < 5) l.push_back(s); };
  if (edible(t)) {
    const float v = tasteOf(t, today); say(old > 1, "gone off"); say(old > 0.6f && old <= 1, "on the turn"); say(v > 0.6f, "delicious"); say(v > 0.3f && v <= 0.6f, "good"); say(v < -0.25f, "horrible"); say(t.burnt > 0.3f, "burnt"); say(m.raw > 0.35f, "raw"); say(m.sweet > 0.25f, "sweet"); say(m.salt > 0.25f, "far too salty"); say(m.bitter > 0.25f, "bitter"); say(m.sour > 0.3f, "sharp"); say(m.strong > 0.25f, m.strong > 0.7f ? "very strong" : "strong"); say(m.nourish > 0.45f, "filling"); say(m.heal > 0.18f, "good for a wound or a fever"); say(m.calm > 0.3f, "settling"); say(m.venom > 0.12f, m.venom > 0.4f ? "poisonous" : "not quite safe");
  } else {
    say(wielded(t.form) && t.edge > 0.7f, "very sharp"); say(wielded(t.form) && t.form != F::Bow && t.edge < 0.3f, "blunt"); say((t.form == F::Sword || t.form == F::Axe) && !t.hafted, "wants a handle"); say(t.form == F::Bow && !t.strung, "wants a string"); say(m.hard > 0.75f, "very hard"); say(m.hard > 0.5f && m.hard <= 0.75f, "hard"); say(m.tough > 0.75f, "hard to break"); say(finished(t.form) && t.form != F::Candle && m.tough < 0.25f, "brittle"); say(m.fibre > 0.6f, "soft"); say(m.lustre > 0.6f, "bright"); say(m.scent > 0.4f, "sweet-smelling"); say(m.burn > 0.8f && !finished(t.form), "burns fiercely"); say(m.stick > 0.6f, "sticky"); say(m.tan > 0.35f && !finished(t.form), "good for tanning"); say(m.dye > 0.5f, "stains everything"); say(!finished(t.form) && m.melt > 0 && m.melt < 1800 && t.fired <= 0, m.melt < 400 ? "melts easily" : m.melt < 1100 ? "melts in a forge" : "melts in a hot forge"); say(m.venom > 0.4f, "poisonous");
  }
  const std::string hum = t.charm >= 0 && t.charm < kSchools ? std::string(" It hums, very low. There is ") + schoolName(static_cast<School>(t.charm)) + " in it" + (t.charmed > 65 ? ", and a great deal of it." : t.charmed > 35 ? "." : ", a little.") : "";
  return (l.empty() ? "Nothing remarkable." : capital(join(l)) + ".") + hum;
}

const std::vector<Form>& shapesFor(Verb v) {
  static const std::vector<Form> none, shape{F::Loaf, F::Bowl, F::Jar, F::Pot, F::Figure, F::Beads, F::Candle}, carve{F::Spoon, F::Bowl, F::Figure, F::Haft, F::Bow, F::Beads, F::Ring, F::Knife, F::Flute}, hammer{F::Knife, F::Sword, F::Axe, F::Plate, F::Pot, F::Ring}, sew{F::Cloak, F::Shirt, F::Boots};
  return v == Verb::Shape ? shape : v == Verb::Carve ? carve : v == Verb::Hammer ? hammer : v == Verb::Sew ? sew : none;
}

BizKind craftOf(Verb v, const std::vector<Thing>& in) {
  float heal = 0, clay = 0, meat = 0, metal = 0, sweet = 0; for (const Thing& t : in) { const Matter m = mixture(t); heal = std::max(heal, m.heal + m.calm); clay = std::max(clay, shareOf(t, S::Clay)); meat = std::max(meat, m.savour); metal = std::max(metal, m.metal); sweet = std::max(sweet, m.sweet); }
  switch (v) {
    case Verb::Smelt: case Verb::Hammer: case Verb::Quench: case Verb::Sharpen: return BizKind::Smithy;
    case Verb::Spin: case Verb::Weave: return BizKind::Weaver; case Verb::Sew: return BizKind::Tailor;
    case Verb::Carve: return BizKind::Carpenter; case Verb::Shape: return clay > 0.4f ? BizKind::Builder : BizKind::Bakery;
    case Verb::Join: case Verb::Polish: return metal > 0.3f ? BizKind::Smithy : BizKind::Carpenter;
    case Verb::Keep: return BizKind::Tavern; case Verb::Grind: return heal > 0.4f ? BizKind::Apothecary : BizKind::Mill;
    case Verb::Bake: return clay > 0.4f ? BizKind::Builder : BizKind::Bakery;
    case Verb::Cut: case Verb::Dry: return heal > 0.4f ? BizKind::Apothecary : BizKind::Butcher;
    default: return heal > 0.4f && meat < 0.6f ? BizKind::Apothecary : BizKind::Bakery;
  }
}

Made workOn(Verb v, const std::vector<Thing>& in, Form shape, Heat heat, float skill, float luck, int32_t today) {
  Made out; if (in.empty()) { out.text = "You need something to work on."; return out; }
  const auto no = [&](const std::string& s) { out.ok = false; out.text = s; return out; };
  const Thing& a = in[0]; const Matter m = matterOf(a, today); const float hand = unit(0.12f + skill * 0.0075f + (luck - 0.5f) * 0.36f), hot = heat == Heat::Gentle ? 0.0f : heat == Heat::Steady ? 1.0f : 2.0f; const std::string was = thingName(a, today);
  if (in.size() > 8) return no("That is more than two hands can manage at once.");
  float total = 0; for (const Thing& t : in) total += t.size; if (total > 30) return no("That is too much to work on at once.");
  // Everything together, by weight.
  Thing mix; mix.size = total; mix.made = today; mix.tint = -1; { int32_t oldest = today; float cooked = 0, burnt = 0, dry = 0, work = 0; for (const Thing& t : in) { for (const Part& p : t.parts) mix.parts.push_back({p.stuff, p.share * t.size}); cooked += t.cooked * t.size; burnt += t.burnt * t.size; dry += t.dry * t.size; work += t.work * t.size; if (rot(t, today) > 0.5f) oldest = std::min(oldest, t.made); } mix.made = oldest; mix.cooked = unit(cooked / total); mix.burnt = unit(burnt / total); mix.dry = unit(dry / total); mix.work = unit(work / total); tidy(mix.parts); }
  const Matter all = matterOf(mix, today); std::string& s = out.text; Thing t = a; t.count = 1; t.id = 0; t.name.clear(); const std::string slip = hand < 0.25f ? " Your hands are not used to it yet." : hand > 0.85f ? " It comes out just as you meant it to." : "";
  bool anyFinished = false, allEdible = true; for (const Thing& q : in) { anyFinished = anyFinished || finished(q.form); allEdible = allEdible && (edible(q) || shareOf(q, S::Bone) > 0.3f); }
  const auto blendWork = [&](float k) { return unit(mix.work * (1 - k) + hand * k); };
  const float quality = in.size() == 1 && a.work > 0 ? unit(a.work * 0.5f + hand * 0.5f) : hand;

  switch (v) {
    case Verb::Cut: {
      if (in.size() > 1) return no("One thing at a time, or you'll lose a finger.");
      if (finished(a.form)) return no("You would only be spoiling it.");
      if (a.form == F::Liquid || a.form == F::Powder || a.form == F::Pieces) return no("It is as small as a knife will make it.");
      if (m.hard > 0.65f) return no("The knife skids off it. This wants a hammer.");
      t.form = F::Pieces; out.minutes = 10; if (a.form == F::Cooked || a.form == F::Loaf) t.form = a.form; s = "You cut up the " + was + "."; if (t.form == a.form) return no("You could, but you'd only be making crumbs."); break; }
    case Verb::Grind: {
      if (anyFinished) return no("You would only be spoiling it.");
      if (all.water > 0.45f && mix.dry < 0.5f) { t = mix; t.form = F::Paste; t.work = blendWork(0.4f); out.minutes = 15; s = "It is too wet to make a powder. You pound it to a paste."; break; }
      if (all.fibre > 0.6f) return no("It only mats together. This wants spinning.");
      if (all.metal > 0.6f && a.fired > 0) return no("You wear the stone down, and not the metal.");
      t = mix; t.form = F::Powder; t.work = blendWork(0.4f); out.minutes = 15 + static_cast<int>(all.hard * 40); s = "You grind it " + std::string(hand > 0.6f ? "as fine as dust." : "until your arm gives out. There are still lumps."); break; }
    case Verb::Mix: {
      if (in.size() < 2) return no("Mix it with what?");
      if (anyFinished) return no("You can't mix that into anything.");
      bool fibre = false; for (const Thing& q : in) fibre = fibre || q.form == F::Cloth || q.form == F::Thread || q.form == F::Bar || q.form == F::Glass; if (fibre) return no("You can put them in the same bowl, but they won't mix.");
      t = mix; t.work = blendWork(0.5f); bool wetEnough = all.water > 0.5f, lumps = false, powder = true; for (const Thing& q : in) { if (q.form == F::Raw || q.form == F::Pieces) { const Matter k = matterOf(q, today); if (k.water < 0.5f && k.salt < 0.5f && k.stick < 0.45f) lumps = true; } if (q.form != F::Powder && shareOf(q, S::Salt) < 0.9f) powder = false; }
      const bool sticky = all.stick > 0.16f || (all.melt > 0 && all.melt < 400 && all.burn > 0.4f); t.form = powder ? F::Powder : all.water > 0.62f && !(all.stick > 0.24f) ? F::Liquid : sticky || wetEnough ? F::Paste : lumps ? F::Pieces : F::Paste; out.minutes = 10;
      s = t.form == F::Liquid ? "You stir it until it is all one colour." : t.form == F::Paste ? "You work it with your hands until it holds together." : t.form == F::Powder ? "You mix it dry." : "You toss it together."; break; }
    case Verb::Shape: {
      if (in.size() > 2) return no("Shape one thing at a time.");
      if (shape == F::Candle) {
        const Thing* wick = nullptr; const Thing* body = nullptr; for (const Thing& q : in) { const Matter k = matterOf(q, today); if (q.form == F::Thread || shareOf(q, S::Reed) > 0.5f) wick = &q; else if (k.burn > 0.6f && k.melt > 0 && k.melt < 400) body = &q; }
        if (!body) return no("That won't burn like a candle. It wants something that melts and burns, like wax or fat.");
        if (!wick) return no("It needs a wick: a bit of thread, or a reed.");
        t = *body; t.count = 1; t.id = 0; t.name.clear(); t.form = F::Candle; t.work = hand; t.size = body->size; out.minutes = 25; s = "You dip the wick, and let it set, and dip it again."; break; }
      if (in.size() > 1) return no("Mix them first.");
      if (std::find(shapesFor(v).begin(), shapesFor(v).end(), shape) == shapesFor(v).end()) return no("What should it be?");
      if (finished(a.form)) return no("It already has a shape.");
      const bool clay = shareOf(a, S::Clay) > 0.45f; if (a.form != F::Paste && !clay) return no(a.form == F::Powder ? "It runs through your fingers. It needs water." : a.form == F::Liquid ? "You can't shape something that pours." : "It won't hold a shape."); if (m.stick < 0.12f) return no("It falls apart as soon as you let go. It needs something sticky in it.");
      if (shape == F::Loaf) { t.form = F::Loaf; if (clay) return no("Nobody would thank you for that loaf."); } else { if (edible(a) && shape != F::Figure) return no("You could, but it would go off by the end of the week."); t.form = shape; t.fired = 0; }
      t.work = quality; out.minutes = clay ? 40 : 10; s = clay ? "You press and turn it until it is " + aForm(shape) + "." + (hand < 0.35f ? " It leans." : "") + " It will fall to mud again unless it is baked." : "You knead it, and shape it, and leave it to sit a while."; if (!clay && shape != F::Loaf) s = "You press it into shape."; break; }
    case Verb::Carve: {
      if (in.size() > 1) return no("One thing at a time. Join them afterwards.");
      if (std::find(shapesFor(v).begin(), shapesFor(v).end(), shape) == shapesFor(v).end()) return no("What should it be?");
      if (finished(a.form)) return no("There isn't enough left to carve.");
      if (a.form != F::Raw && a.form != F::Glass && !(a.form == F::Paste && m.stick > 0.3f)) return no("There is nothing there to carve.");
      if (m.metal > 0.5f) return no("You can't carve metal. Hammer it.");
      if (m.hard < 0.12f) return no("It gives way under the knife. There is nothing to carve.");
      if (m.hard > 0.9f && skill < 45) return no("The knife won't mark it. Somebody with more practice might manage.");
      if (shape == F::Bow && (m.tough < 0.45f || m.hard > 0.6f)) return no("That would snap the first time you drew it.");
      if ((shape == F::Haft || shape == F::Spoon || shape == F::Flute) && m.tough < 0.25f) return no("It would break in your hand.");
      t.form = shape; t.work = unit(hand - std::max(0.0f, m.hard - 0.55f) * 0.35f); if (shape == F::Knife) t.edge = m.hard * 0.5f; t.dry = 0; out.minutes = 45 + static_cast<int>(m.hard * 90); s = "You cut away everything that isn't " + aForm(shape) + "." + slip; break; }
    case Verb::Boil: {
      // cloth or yarn in a pot of colour
      int cloth = -1, hide = -1; float tan = 0, dye = 0; uint32_t colour = 0; for (size_t i = 0; i < in.size(); ++i) { const Matter k = matterOf(in[i], today); if (cloth < 0 && (in[i].form == F::Thread || in[i].form == F::Cloth || (worn(in[i].form) && in[i].form != F::Plate) || (in[i].form == F::Raw && k.fibre > 0.9f))) cloth = static_cast<int>(i); else if (hide < 0 && shareOf(in[i], S::Hide) > 0.6f && !in[i].leather && !finished(in[i].form)) hide = static_cast<int>(i); else { tan += k.tan * in[i].size; if (k.dye > 0.2f) { colour = dye <= 0 ? k.colour : blend(colour, k.colour, k.dye * in[i].size / (dye + k.dye * in[i].size)); dye += k.dye * in[i].size; } } }
      out.minutes = 45;
      if (cloth >= 0 && dye > 0.2f) { t = in[ix(cloth)]; t.count = 1; t.id = 0; t.name.clear(); t.tint = static_cast<int32_t>(t.tint >= 0 ? blend(static_cast<uint32_t>(t.tint), colour, 0.6f) : colour); s = "You stir it round and round, and lift it out dripping. The colour takes."; break; }
      if (hide >= 0 && tan > 0.3f * in[ix(hide)].size) { t = in[ix(hide)]; t.count = 1; t.id = 0; t.name.clear(); t.form = F::Cloth; t.leather = true; t.made = today; t.work = hand; out.minutes = 240; s = "You soak it and scrape it and soak it again, and the smell gets into everything. By the end it is leather."; break; }
      if (anyFinished) return no("You would only be washing it.");
      float soft = 0; for (const Thing& q : in) { const Matter k = matterOf(q, today); if (k.nourish + k.sweet + k.salt + k.heal + k.scent + k.savour + k.dye + k.stick * 0.4f + k.calm + k.venom > 0.18f || k.water > 0.5f) soft += q.size; } if (soft < total * 0.5f) return no("You boil it for an hour. It gets hot, and then it gets cold.");
      if (all.stick > 0.33f && all.sweet < 0.2f && all.nourish < 0.25f && shareOf(mix, S::Clay) < 0.3f && all.heal < 0.2f) { t = mix; t.form = F::Paste; t.cooked = 1; t.dry = 0; t.made = today; for (Part& p : t.parts) if (p.stuff == S::Water) p.share *= 0.2f; tidy(t.parts); t.work = hand; out.minutes = 180; s = "It boils down slowly to something thick that will not come off the spoon."; break; }
      if (all.nourish + all.savour + all.heal + all.sweet + all.scent + all.calm > 0.1f) { float kept = 0; for (Part& p : mix.parts) { if (woody(p.stuff) || p.stuff == S::Bone || p.stuff == S::Antler || p.stuff == S::Feather || p.stuff == S::Stone || p.stuff == S::Flint || p.stuff == S::Sand) p.share *= 0.12f; kept += p.share; } mix.size = total = std::max(0.5f, total * kept); tidy(mix.parts); }  // what will not soften is fished out again
      t = mix; { const float need = total * (all.water > 0.6f ? 0.0f : 1.15f); if (need > 0) { t.parts.push_back({S::Water, need / total}); t.size = total + need; } tidy(t.parts); }
      t.form = F::Liquid; t.dry = 0; t.fired = 0; t.kept = -1; t.cooked = unit(mix.cooked + 0.75f + 0.15f * hot); t.burnt = unit(mix.burnt * 0.5f + (hot > 1.5f && hand < 0.45f ? 0.45f : 0)); t.work = blendWork(0.75f); t.made = rot(mix, today) > 1 ? mix.made : today;
      s = t.burnt > 0.3f ? "It catches on the bottom while you are looking for the spoon." : hot < 0.5f ? "You let it steep, just under the boil." : "You let it bubble until it smells like something."; break; }
    case Verb::Bake: {
      if (in.size() > 4) return no("It won't all fit over the fire.");
      const float clay = shareOf(mix, S::Clay); t = in.size() == 1 ? t : mix; if (in.size() > 1 && anyFinished) return no("One at a time."); out.minutes = 40;
      if (a.fired > 0 && in.size() == 1) return no("It gets hot. Nothing else happens.");
      if (a.form == F::Cloth || a.form == F::Thread || (worn(a.form))) return no("You would only be setting fire to it.");
      if (clay > 0.45f) { if (!finished(t.form)) return no("Baked as it is, it would only be a brick. Give it a shape."); if (hot < 0.5f) { t.dry = 1; s = "It dries, but it isn't hot enough to do more than that."; break; } if (hot > 1.5f && hand < 0.4f) { out.ok = true; out.thing = Thing{}; out.thing.count = 0; out.minutes = 180; s = "There is a crack like a slammed door, and then there are pieces of it all over the hearth."; return out; } t.fired = hot > 1.5f ? 1.0f : 0.7f; t.work = quality; out.minutes = 240; s = "You bank the fire up round it and leave it until evening. It rings when you tap it."; break; }
      bool wood = true; for (const Part& p : t.parts) if (!woody(p.stuff) && p.stuff != S::Resin && p.stuff != S::Nuts && p.stuff != S::Bone && p.stuff != S::Antler && p.stuff != S::Yarrow) wood = false;
      if (wood && !edible(t)) { if (finished(t.form)) return no("You would only be burning it."); t = Thing{}; t.made = today; t.size = std::max(1.0f, total * 0.6f); t.form = hot > 1.5f ? F::Powder : F::Raw; t.parts = {{hot > 1.5f ? S::Ash : S::Charcoal, 1}}; out.minutes = hot > 1.5f ? 60 : 240; s = hot > 1.5f ? "It burns very well. You are left with ash." : "You smother it with turf and let it smoulder. What comes out is black, light and clean."; break; }
      if (all.melt > 0 && all.melt < 400 && all.nourish < 0.5f) { t = mix; t.form = F::Paste; t.work = blendWork(0.5f); s = "It goes clear and runs together, and sets again as it cools."; if (hot > 0.5f && all.burn > 0.6f && luck < (hot > 1.5f ? 0.45f : 0.12f) - skill * 0.002f) { out.flare = true; s = "It spits, and then the whole pan goes up."; t.burnt = 0.9f; } break; }
      if (all.hard > 0.55f || all.metal > 0.3f) return no("It gets hot, and then it gets cold. This fire won't do any more than that.");
      if (all.fibre > 0.7f) return no("You would only be setting fire to it.");
      if (a.form == F::Liquid && in.size() == 1) { // boiled away
        for (Part& p : t.parts) if (p.stuff == S::Water) p.share = 0;
        const float rest = [&] { float q = 0; for (const Part& p : t.parts) q += p.share; return q; }(); if (rest <= 0.001f) return no("It boils away, and there is nothing left at all."); t.size = std::max(0.5f, a.size * rest); tidy(t.parts); t.form = all.salt / std::max(0.01f, 1 - all.water) > 0.6f ? F::Powder : F::Paste; t.kept = -1; t.cooked = 1; out.minutes = 120; s = "You let the water go, and keep what it leaves behind."; break; }
      const float need = t.form == F::Loaf ? 1.0f : 0.9f, reach = 0.55f + 0.45f * hot, over = std::max(0.0f, reach - need) * (1.15f - hand); t.cooked = unit(std::max(t.cooked, reach)); t.burnt = unit(t.burnt + (hot > 1.5f ? over * 1.3f : over * 0.6f)); if (t.form != F::Loaf) t.form = t.form == F::Paste && all.stick > 0.2f && all.nourish > 0.3f ? F::Loaf : F::Cooked; t.work = in.size() == 1 && a.form == F::Loaf ? quality : blendWork(0.8f); t.dry = std::max(t.dry, t.form == F::Loaf ? 0.1f : 0.0f); if (rot(mix, today) <= 1) t.made = today;
      if (hot > 1.5f && all.burn > 0.5f && luck < 0.3f - skill * 0.002f) { out.flare = true; t.burnt = 0.9f; } s = out.flare ? "The fat catches, and the fire comes up out of the pan to meet you." : t.burnt > 0.5f ? "Black on the outside. You scrape what you can." : t.cooked < 0.7f ? "It is still soft in the middle. A hotter fire would have done it." : t.burnt > 0.2f ? "It catches along one side before you can turn it." : t.form == F::Loaf ? "It rises, and browns, and people passing the door slow down." : "It hisses and browns."; break; }
    case Verb::Dry: {
      if (in.size() > 1) return no("Hang them up one at a time.");
      if (finished(a.form) || a.form == F::Bar || a.form == F::Glass || a.form == F::Liquid) return no("There is no drying that.");
      if (a.dry > 0.8f || m.keep > 5000) return no("It is as dry as it will get.");
      if (rot(a, today) > 1) return no("It is too late for that.");
      t.dry = 1; t.made = today; t.size = std::max(0.5f, a.size * 0.8f); out.minutes = 60; s = "You hang it in the smoke and turn it now and again. It will keep."; break; }
    case Verb::Keep: {
      if (in.size() > 1) return no("Mix them first.");
      if (a.form != F::Liquid) return no("Only something that pours can be sealed up and left.");
      if (a.kept >= 0) return no("It is already put away. Leave it alone.");
      t.kept = today; out.minutes = 10; t.work = quality; s = m.sweet > 0.08f ? "You seal it and put it somewhere dark. Sweet things turn into something else if they are left. Give it a week or two." : "You seal it and put it somewhere dark. There is nothing sweet in it, so don't expect much."; break; }
    case Verb::Smelt: {
      float fuel = 0, metal = 0, flux = 0, carbon = 0, sand = 0, need = 0; std::vector<Part> keep; uint32_t stain = 0; bool stained = false;
      for (const Thing& q : in) for (const Part& p : q.parts) { const float w = p.share * q.size; const Matter& k = matterOf(p.stuff); if (metalStuff(p.stuff)) { const float yield = q.fired > 0 ? 1.0f : k.metal; metal += w * yield; keep.push_back({p.stuff, w * yield}); need = std::max(need, p.share * q.size > 0.12f * total ? (k.melt) : 0.0f); } else if (p.stuff == S::Charcoal || p.stuff == S::Coal) { if (q.fired > 0) keep.push_back({S::Charcoal, w}); else { fuel += w; carbon += w * (p.stuff == S::Coal ? 0.03f : 0.06f); } } else if (p.stuff == S::Sand || p.stuff == S::Flint) sand += w; else if (p.stuff == S::Ash || p.stuff == S::Salt || p.stuff == S::Chalk) flux += w; if (k.dye > 0.5f || p.stuff == S::CopperOre) { stain = k.colour; stained = true; } }
      const float heatOf = 1150 + 190 * hot + (fuel > 0 ? 90.0f : 0.0f) + skill * 1.2f; out.minutes = 180;
      if (sand > 0.5f * total - fuel * 0.5f && metal < sand * 0.4f && sand > 0.4f) { const float melts = 1700 - std::min(0.35f, flux / (sand + flux)) * 1900; if (heatOf < melts) return no(flux <= 0 ? "The sand glows, and stays sand. It needs something to help it melt. Ash, perhaps, or salt." : "The sand slumps, and stops. It wants more heat, or more ash."); t = Thing{}; t.made = today; t.form = F::Glass; t.fired = 1; t.size = std::max(1.0f, sand); t.parts = {{S::Sand, sand}, {S::Ash, std::max(0.01f, flux)}}; tidy(t.parts); if (stained) t.tint = static_cast<int32_t>(stain); t.work = hand; s = "It goes from a heap to a puddle to something you can see through."; break; }
      if (metal < 0.2f) return no("You heat it until it is white. It was never going to be metal.");
      if (heatOf < need) return no("It glows, and stays as it is. It needs a hotter fire than this.");
      t = Thing{}; t.made = today; t.form = F::Bar; t.fired = 1; t.size = std::max(0.5f, metal * (0.7f + 0.3f * hand)); t.parts = keep; if (carbon > 0) t.parts.push_back({S::Charcoal, std::min(0.14f * metal, carbon)}); tidy(t.parts); t.work = hand; s = "It runs, bright as the sun through a keyhole, and you pour it off the dross. What sets in the mould is " + alloy(t) + "."; break; }
    case Verb::Hammer: {
      if (in.size() > 1) return no("Smelt them together first.");
      if (std::find(shapesFor(v).begin(), shapesFor(v).end(), shape) == shapesFor(v).end()) return no("What should it be?");
      if (finished(a.form)) return no("You could, but you'd have to smelt it down first.");
      if (a.form != F::Bar) { if (m.hard > 0.75f && m.tough < 0.3f && m.metal < 0.3f && shape == F::Knife) { t.form = F::Knife; t.work = hand; t.edge = 0.75f; out.minutes = 30; s = "You strike it at the edge, and a long flake comes away with a sound like a plate breaking. It is sharper than most steel."; break; } return no(m.metal > 0.3f ? "It crumbles. The metal has to be got out of it first." : m.hard < 0.4f ? "You flatten it. It was better before." : "It shatters, and not usefully."); }
      const float needs = shape == F::Plate ? 3.0f : shape == F::Sword ? 2.0f : shape == F::Axe ? 1.5f : shape == F::Pot ? 1.5f : 0.4f; if (a.size < needs) return no("There isn't enough metal for that. You would need about " + std::to_string(static_cast<int>(needs / std::max(0.1f, a.size) + 0.99f)) + " bars like this one, smelted together."); if (m.tough < 0.35f) return no("It cracks at the third blow. There is something wrong with the mix.");
      t.form = shape; t.edge = shape == F::Knife || shape == F::Sword || shape == F::Axe ? 0.25f + 0.2f * hand : 0.0f; t.work = unit(hand * 0.8f + a.work * 0.2f); t.temper = 0; out.minutes = shape == F::Ring || shape == F::Knife ? 60 : 180; s = "You heat it and beat it and heat it again, until it is " + aForm(shape) + "." + slip; break; }
    case Verb::Quench: {
      if (in.size() > 1) return no("One at a time.");
      if (m.metal < 0.5f || a.fired <= 0 || !finished(a.form)) return no("It hisses. That's all.");
      if (a.temper > 0) return no("It has been done once. Again would crack it.");
      const float carbon = shareOf(a, S::Charcoal); if (m.tough < 0.5f && luck < 0.5f - skill * 0.004f) { out.ok = true; out.thing = Thing{}; out.thing.count = 0; out.minutes = 15; s = "It goes into the water with a scream, and comes out in two pieces."; return out; }
      t.temper = unit(0.25f + carbon * 12); out.minutes = 15; s = "It goes into the water with a scream. " + std::string(carbon > 0.02f ? "It comes out harder than it went in." : "It makes less difference than you hoped. Metal needs a little charcoal in it to harden."); break; }
    case Verb::Sharpen: { if (in.size() > 1) return no("One at a time."); if (a.form != F::Knife && a.form != F::Sword && a.form != F::Axe) return no("There is no edge on that."); const float best = unit(0.25f + m.hard * 0.85f); if (a.edge >= best - 0.02f) return no("It is as sharp as it can be."); t.edge = std::min(best, a.edge + 0.15f + 0.45f * hand); out.minutes = 25; s = "You draw it along the stone until it will " + std::string(t.edge > 0.8f ? "split a hair." : t.edge > 0.55f ? "cut cloth." : "cut bread, if the bread is soft."); break; }
    case Verb::Spin: { if (anyFinished || all.fibre < 0.42f) return no("It won't hold together as a thread."); for (const Thing& q : in) if (q.form == F::Cloth || q.form == F::Thread || q.leather) return no("It has been spun already."); t = mix; t.form = F::Thread; t.work = hand; t.dry = 1; t.made = today; for (const Thing& q : in) if (q.tint >= 0) { t.tint = static_cast<int32_t>(t.tint < 0 ? static_cast<uint32_t>(q.tint) : blend(static_cast<uint32_t>(t.tint), static_cast<uint32_t>(q.tint), 0.5f)); } out.minutes = 60; s = "You twist and draw, twist and draw, and it goes on for a very long time." + slip; break; }
    case Verb::Weave: { for (const Thing& q : in) if (q.form != F::Thread) return no("Only thread can be woven."); if (total < 2) return no("There isn't enough thread there for a handkerchief. Two at least."); t = mix; t.form = F::Cloth; t.work = blendWork(0.6f); t.dry = 1; t.made = today; for (const Thing& q : in) if (q.tint >= 0) t.tint = static_cast<int32_t>(t.tint < 0 ? static_cast<uint32_t>(q.tint) : blend(static_cast<uint32_t>(t.tint), static_cast<uint32_t>(q.tint), 0.5f)); out.minutes = 150; s = "The shuttle goes over and back, over and back, and the cloth comes down towards you a finger at a time."; break; }
    case Verb::Sew: { if (std::find(shapesFor(v).begin(), shapesFor(v).end(), shape) == shapesFor(v).end()) return no("What should it be?"); for (const Thing& q : in) if (q.form != F::Cloth && q.form != F::Thread) return no("You can only sew cloth or leather."); if (a.form != F::Cloth) return no("Start with the cloth."); const float needs = shape == F::Boots ? 1.0f : 2.0f; if (total < needs) return no("There isn't enough cloth."); if (shape == F::Boots && !a.leather) return no("They would last a week. Boots want leather.");
      t = mix; t.form = shape; t.leather = a.leather; t.tint = a.tint; t.work = blendWork(0.7f); t.dry = 0; t.cooked = 0; out.minutes = 180; s = "You cut it out on the table, and sew until the light goes." + slip; break; }
    case Verb::Join: {
      if (in.size() < 2) return no("Join it to what?");
      size_t base = in.size(); for (size_t i = 0; i < in.size() && base == in.size(); ++i) if (finished(in[i].form) && in[i].form != F::Haft) base = i; if (base == in.size()) return no("Start with something that is finished, and add to it."); t = in[base]; t.count = 1; t.id = 0; t.name.clear(); float extra = 0, craft = t.work * t.size, weight = t.size; bool glue = false, did = false; std::vector<Part> parts; for (const Part& p : t.parts) parts.push_back({p.stuff, p.share * t.size});
      for (const Thing& q : in) if (q.form == F::Thread || (matterOf(q, today).stick > 0.3f && q.form == F::Paste)) glue = true;
      for (size_t i = 0; i < in.size(); ++i) { if (i == base) continue; const Thing& q = in[i]; const Matter k = matterOf(q, today);
        if (q.form == F::Haft && (t.form == F::Sword || t.form == F::Axe || t.form == F::Knife) && !t.hafted) { t.hafted = true; did = true; s = "You fit the handle, and wedge it, and it sits in your hand as if it had always been there."; craft += q.work; weight += 1; parts.push_back({q.parts[0].stuff, 0.12f * t.size}); }
        else if (q.form == F::Thread && t.form == F::Bow && !t.strung) { t.strung = true; did = true; s = "You string it. It hums when you let go."; craft += q.work; weight += 1; }
        else if (q.form == F::Thread || (k.stick > 0.3f && q.form == F::Paste)) continue;
        else if ((k.lustre > 0.2f || q.form == F::Beads || q.form == F::Glass) && (glue || k.hard > 0.3f)) { extra = 0.2f * t.size; parts.push_back({q.parts[0].stuff, extra}); did = true; s = "You cut a seat for it, and set it, and hold your breath until it holds."; craft += hand; weight += 1; }
        else return no("You hold them together. When you let go, they come apart. " + std::string(glue ? "" : "Thread or glue might help.")); }
      if (!did) return no("There is nothing there to join.");
      t.parts = parts; tidy(t.parts); t.work = unit(craft / weight); out.minutes = 40; break; }
    case Verb::Polish: { if (in.size() > 1) return no("One at a time."); if (!finished(a.form) && a.form != F::Glass) return no("Finish it first."); if (a.polish > 0.95f) return no("You can already see your face in it."); if (m.hard < 0.25f) return no("It won't take a shine."); t.polish = unit(a.polish + 0.35f + 0.5f * hand); t.work = unit(a.work + 0.05f * hand); out.minutes = 40; s = "You rub it with sand, and then with ash, and then with your sleeve. It begins to look like something."; break; }
    default: return no("Nothing happens.");
  }
  // What was done, in order, for the book.
  static const char* const done[] = {"cut up", "ground", "mixed", "shaped", "carved", "boiled", "baked", "dried", "put away", "smelted", "hammered", "quenched", "sharpened", "spun", "woven", "sewn", "joined", "polished"};
  if (in.size() == 1) t.how = a.how + ", " + done[static_cast<int>(v)]; else { std::vector<std::string> l; for (size_t i = 0; i < in.size(); ++i) { int k = 1; bool had = false; for (size_t j = 0; j < in.size(); ++j) if (thingName(in[j], today) == thingName(in[i], today) && j != i) { if (j < i) had = true; ++k; } if (!had) l.push_back((k > 1 ? std::to_string(k) + " " : std::string()) + thingName(in[i], today)); } t.how = join(l) + ", " + done[static_cast<int>(v)]; }
  if (v == Verb::Bake && heat != Heat::Steady) t.how += heat == Heat::Gentle ? " slowly" : " hot";
  if (t.how.size() > 180) t.how = t.how.substr(t.how.size() - 180);
  t.count = 1; out.thing = t; out.ok = true; return out;
}

}  // namespace hz
