// Everything that differs between the peoples is in this file, so a name or a number is one edit.
#include "horizon/folk.h"
#include "horizon/town.h"
#include <algorithm>

namespace hz {
namespace {
constexpr int kGrown = 18 * kDaysPerYear;  // every people grows up at the same speed

const FolkInfo kInfo[] = {
  {"human", "humans", "human", 1.0f, 1, 1, 1, {BizKind::Count, BizKind::Count}, true},
  {"half-elf", "half-elves", "half-elven", 1.7f, 1, 0.95f, 1.01f, {BizKind::Count, BizKind::Count}, true},
  {"high elf", "high elves", "high elven", 12, 0.85f, 0.75f, 1.08f, {BizKind::School, BizKind::Weaver}, true},
  {"wood elf", "wood elves", "wood elven", 8, 0.9f, 0.8f, 1.02f, {BizKind::Woodcutter, BizKind::Apothecary}, false},
  {"dark elf", "dark elves", "dark elven", 8, 0.9f, 0.8f, 1.0f, {BizKind::Apothecary, BizKind::Temple}, false},
  {"dwarf", "dwarves", "dwarven", 4, 1.1f, 0.95f, 0.78f, {BizKind::Smithy, BizKind::Mine}, true},
  {"halfling", "halflings", "halfling", 1.3f, 1.25f, 1, 0.62f, {BizKind::Bakery, BizKind::Tavern}, true},
  {"gnome", "gnomes", "gnomish", 4, 0.85f, 0.85f, 0.6f, {BizKind::Carpenter, BizKind::Smithy}, true},
  {"orc", "orcs", "orcish", 0.85f, 1.2f, 1, 1.12f, {BizKind::Pasture, BizKind::Butcher}, false},
  {"half-orc", "half-orcs", "half-orcish", 0.95f, 1.1f, 1, 1.07f, {BizKind::Watch, BizKind::Builder}, true},
  {"goblin", "goblins", "goblin", 0.7f, 1.1f, 0.9f, 0.64f, {BizKind::Store, BizKind::Tailor}, false},
  {"beastfolk", "beastfolk", "beastfolk", 0.9f, 1.05f, 1.1f, 1.02f, {BizKind::Temple, BizKind::Pasture}, false},
  {"lizardfolk", "lizardfolk", "lizardfolk", 1.4f, 0.8f, 1.15f, 1.05f, {BizKind::Fishery, BizKind::Farm}, false},
};
static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == static_cast<size_t>(Folk::Count));

struct Names { const char* women[12]; const char* men[12]; const char* family[12]; };
const Names kNames[] = {  // from High Elf on; humans and half-elves use the Vale's own
  {{"Caelwyn","Ithiriel","Aurelise","Saelanna","Mirethil","Lothiere","Elarindel","Vaeloria","Nimuelle","Thessaline","Ysilde","Orlaithe"}, {"Aerendil","Caladrel","Thalorien","Ilmarin","Faelivar","Sorandel","Vethriel","Elowarin","Lisandre","Maerithal","Corvaniel","Ithramir"}, {"Aelindriel","Vaelorane","Silmareth","Therindale","Orivalle","Celandrine","Lirasende","Mithravel","Ysorelle","Faravelle","Elsinane","Thalavire"}},
  {{"Aiyana","Tahlia","Little Otter","Nayeli","Winona","Kaya","Sings Twice","Onawa","Chenoa","Mika","Red Heron","Salali"}, {"Tahlo","Dakoto","Young Elk","Kohana","Takoda","Ahanu","Quiet Fox","Mahto","Elan","Nodin","Two Crows","Hototo"}, {"Longstep","Reed","Fernfoot","Hollowoak","Rainwalker","Highbranch","Mossback","Stillwater","Thornbow","Leafturner","Farsight","Redbark"}},
  {{"Nammu","Ilat","Ninsara","Belit","Erishti","Ashara","Kubaba","Tashmet","Nidaba","Semiran","Anunit","Zamira"}, {"Essur","Naram","Ibbi","Shulgan","Enkar","Belshar","Uruk","Zababa","Hammar","Ishkun","Lugal","Adad"}, {"Shara","Essur","Ninlil","Belshar","Ishme","Enlil","Tirzu","Nabu","Urshan","Ereshti","Sargan","Inanna"}},
  {{"Brunna","Dagna","Helka","Torva","Gudra","Marta","Hilde","Oddny","Sigga","Borghild","Vigga","Runhild"}, {"Dorgrim","Thrandur","Boldur","Hallgar","Dursten","Magni","Orsik","Grundal","Keldar","Brokk","Stigand","Hodd"}, {"Deepdelver","Stonehand","Lampwright","Ironlung","Coldchisel","Underdoor","Anvilsong","Goldsifter","Longtunnel","Granitebrow","Slowhammer","Ninthlamp"}},
  {{"Pippa","Rosie","Marigold","Dilly","Clover","Tuppence","Nutmeg","Poppy","Bramble","Honey","Lettice","Posy"}, {"Barley","Corby","Ned","Wilkin","Toby","Hob","Jasper","Ferdy","Rollo","Basil","Dob","Perkin"}, {"Honeycrock","Warmloaf","Butterwell","Pennypot","Crumbe","Larder","Sweetapple","Goodkettle","Shortlane","Plumley","Ovenhouse","Tealeaf"}},
  {{"Pim","Tink","Bixa","Nell","Fizz","Dot","Wizzy","Quilla","Trix","Lumi","Zook","Minka"}, {"Pip","Fenn","Gimble","Tock","Boz","Wick","Dabble","Nib","Sprocket","Jinks","Orlo","Bodkin"}, {"Cogswright","Springwell","Brasswick","Fusewell","Tinderbox","Whirligig","Gearsley","Coppercoil","Spindlewright","Patchpenny","Quickfuse","Dialsworth"}},
  {{"Urzha","Mog","Grisha","Baroka","Shelur","Ghorza","Yazga","Durza","Moruk","Lagra","Ushat","Borba"}, {"Karg","Ogol","Murzush","Drogan","Ghash","Urgrim","Bolgar","Thokk","Mazgar","Rurk","Garrok","Shagol"}, {"Mogsdaughter","Urzhason","Mogson","Urzhasdaughter","Yazgason","Yazgasdaughter","Barokason","Ghorzason","Durzasdaughter","Lagrason","Borbason","Borbasdaughter"}},
  {{"Halla","Grisha","Mara","Urda","Sigrun","Yazga","Bryna","Rokka","Tova","Ghorza","Hedda","Morga"}, {"Torvald","Karg","Rolf","Drogan","Hakon","Thokk","Egil","Grim","Ulfar","Mazgar","Sten","Bolgar"}, {"Halvard","Greywether","Longfell","Stormwall","Ironside","Northgate","Broadback","Winterhouse","Oxley","Ridgeway","Hardacre","Holmgard"}},
  {{"Snag","Nix","Pokka","Squee","Tizzy","Mudge","Skiv","Rikka","Zig","Bitsy","Scrat","Nabby"}, {"Grub","Snik","Bodge","Krix","Wort","Fidget","Razz","Nobb","Skab","Twitch","Mizzle","Spug"}, {"Two-Boots","Not-Me","Quickpockets","Goose-Friend","Of-The-Roof","Halfcandle","Best-Hat","Nine-Lives","Borrowed","Loudly","Under-Cart","Good-As-New"}},
  {{"Ishani","Meenal","Kavari","Leela","Priyali","Anjuri","Sarasi","Tarini","Veda","Charita","Mohana","Nilasha"}, {"Ravindra","Dev","Arjuna","Kiran","Haresh","Vikram","Sohan","Jayant","Manav","Rohit","Tejas","Ashvin"}, {"Devani","Acharan","Meenali","Gurudev","Shantali","Rishan","Ravindran","Bhaskari","Tarakan","Vedanti","Kiranji","Jayantal"}},
  {{"Itzel","Xochimar","Tezca","Yaretzi","Nenet","Ixtali","Zyanya","Quetza","Meztli","Eleuia","Papan","Xiuhna"}, {"Cuallan","Tlalli","Xolot","Ocelan","Tepiltzin","Necahual","Izcali","Matlal","Yaotl","Chicua","Teyacan","Huemac"}, {"Under-Rain","At-Low-Water","Before-Thunder","Still-Asleep","Looking-Up","In-The-Reeds","Facing-South","Past-Midnight","After-The-Flood","Holding-On","Second-Out","By-Lamplight"}},
};
static_assert(sizeof(kNames) / sizeof(kNames[0]) + 2 == static_cast<size_t>(Folk::Count));
}  // namespace

const FolkInfo& folkInfo(Folk f) { return kInfo[static_cast<size_t>(f) < static_cast<size_t>(Folk::Count) ? static_cast<size_t>(f) : 0]; }

int bodyAge(Folk f, int daysLived) {
  if (f == Folk::Human || daysLived <= kGrown) return daysLived / kDaysPerYear;
  return static_cast<int>((static_cast<float>(kGrown) + static_cast<float>(daysLived - kGrown) / folkInfo(f).pace + 0.5f) / static_cast<float>(kDaysPerYear));
}

int daysLivedAt(Folk f, int bodyYears) {
  const int plain = bodyYears * kDaysPerYear; if (f == Folk::Human || plain <= kGrown) return plain;
  return kGrown + static_cast<int>(static_cast<float>(plain - kGrown) * folkInfo(f).pace + 0.99f);
}

// An elf and a human have a half-elf, an orc and a human a half-orc. Anybody else's child takes after one of them.
Folk childFolk(Folk m, Folk f, Rng& r) {
  const bool other = r.chance(0.5f);
  if (m == f) return m;
  if ((isElf(m) && f == Folk::Human) || (isElf(f) && m == Folk::Human)) return Folk::HalfElf;
  if ((m == Folk::Orc && f == Folk::Human) || (f == Folk::Orc && m == Folk::Human)) return Folk::HalfOrc;
  return other ? m : f;
}

bool couldBeParent(Folk parent, Folk child) {
  return parent == child || (child == Folk::HalfElf && (isElf(parent) || parent == Folk::Human)) || (child == Folk::HalfOrc && (parent == Folk::Orc || parent == Folk::Human));
}

float folkView(Folk a, Folk b) {
  using F = Folk; if (a == b) return bretonnian(a) ? 0.0f : 0.5f;
  if ((a == F::HighElf && b == F::DarkElf) || (a == F::DarkElf && b == F::HighElf)) return -0.8f;  // each says the other ruined the Union
  if (bretonnian(a) && bretonnian(b)) return 0;  // neighbours, here
  switch (b) {
    case F::Halfling: return 0.35f;              // trusted by everyone
    case F::Gnome: return 0.3f;                  // liked by everyone, and kept from the powder store
    case F::Goblin: return -0.6f;                // every missing chicken
    case F::Orc: return a == F::HalfOrc ? 0.3f : a == F::Goblin ? 0.1f : -0.5f;
    case F::HalfOrc: return a == F::Orc ? 0.3f : a == F::Dwarf ? 0.1f : -0.2f;
    case F::Beastfolk: return -0.15f;            // stared at, rather than hated
    case F::Human: return isElf(a) ? -0.35f : a == F::Lizardfolk ? -0.2f : 0;
    case F::HalfElf: return a == F::HighElf ? -0.3f : 0;
    case F::HighElf: return a == F::Human ? -0.35f : -0.15f;
    case F::DarkElf: return -0.3f;
    default: return 0;
  }
}

std::string folkGiven(Folk f, bool female, Rng& r) {
  if (bretonnian(f) || f >= Folk::Count) return givenName(female, r);
  const Names& n = kNames[static_cast<size_t>(f) - 2]; return (female ? n.women : n.men)[r.below(12)];
}

std::string folkFamily(Folk f, Rng& r) {
  if (bretonnian(f) || f >= Folk::Count) return familyName(r.below(50));
  return kNames[static_cast<size_t>(f) - 2].family[r.below(12)];
}

std::string anFolk(Folk f) { const std::string n = folkInfo(f).one; return (n[0] == 'o' ? "an " : "a ") + n; }

std::string orcName(const std::string& family, bool female) {  // Mogsdaughter's brother is Mogson
  const std::string d = "sdaughter", s = "son"; auto ends = [&](const std::string& t) { return family.size() > t.size() && family.compare(family.size() - t.size(), t.size(), t) == 0; };
  if (female && ends(s)) return family.substr(0, family.size() - s.size()) + d;
  if (!female && ends(d)) return family.substr(0, family.size() - d.size()) + s;
  return family;
}

// ---------------------------------------------------------------- what a town does with it
int Town::trueAge(const Person& p) const { return ((p.alive ? today() : p.deathDay) - p.birthDay) / kDaysPerYear; }

// Who turns up in a place like this. Most families here are human or half-elven.
Folk Town::pickFolk(Rng& r) const {
  static const float mix[] = {44, 30, 2.5f, 3.5f, 1.3f, 4.5f, 6, 2.5f, 1.3f, 2, 1.2f, 1.2f, 1.4f};
  float w[static_cast<size_t>(Folk::Count)], sum = 0;
  for (size_t i = 0; i < static_cast<size_t>(Folk::Count); ++i) { w[i] = mix[i] * (i > 1 && kind_ == SiteKind::Village ? 0.6f : 1.0f); }
  auto many = [&](Folk f, float k) { w[static_cast<size_t>(f)] *= k; };
  switch (living_) {
    case Living::Mining: many(Folk::Dwarf, 4); many(Folk::Gnome, 1.5f); break; case Living::Farming: many(Folk::Halfling, 1.8f); break;
    case Living::Logging: many(Folk::WoodElf, 3); break; case Living::Fishing: many(Folk::Lizardfolk, 2.5f); break;
    case Living::Herding: many(Folk::Orc, 2.5f); many(Folk::HalfOrc, 1.5f); break; default: break;
  }
  for (float x : w) sum += x;
  float v = r.unit() * sum; size_t k = 0; while (k + 1 < static_cast<size_t>(Folk::Count) && v >= w[k]) v -= w[k++]; return static_cast<Folk>(k);
}

// Most people marry within their own people. Here, human and half-elf hardly counts as a difference.
Folk Town::matchFolk(Folk f, Rng& r) const {
  const float v = r.unit();
  if (bretonnian(f)) return v < 0.05f ? pickFolk(r) : v < 0.30f ? (f == Folk::Human ? Folk::HalfElf : Folk::Human) : f;
  return v < 0.82f ? f : pickFolk(r);
}

// Orcs carry their mother's name. Some peoples give each child a name of its own, and the rest share the family's.
std::string Town::childFamily(Folk f, bool female, const Person& mum, const Person* dad) {
  if (f == Folk::Orc) return mum.given + (female ? "sdaughter" : "son");
  if (!folkInfo(f).shares) return folkFamily(f, rng_);
  for (const Person* q : {&mum, dad}) if (q && !q->family.empty() && folkInfo(q->folk).shares) return q->family;
  return folkFamily(f, rng_);
}

float Town::folkWarmth(const Person& a, const Person& b) const {
  if (a.folk == b.folk) return bretonnian(a.folk) ? 0.0f : 0.10f;
  auto side = [&](const Person& p, const Person& q) { const float v = folkView(p.folk, q.folk); return v > 0 ? v * 0.16f : v * 0.26f * clampf(0.75f - p.trait[Openness] * 0.6f - p.trait[Kindness] * 0.5f, 0, 1.5f); };
  return side(a, b) + side(b, a);
}

void Town::setPlayerFolk(Folk f) {
  if (player_ < 0 || f >= Folk::Count) return;
  Person& p = P(player_); if (p.folk == f) return;
  const int a = age(p); p.folk = f; p.birthDay = today() - daysLivedAt(f, a);
}

std::string Town::folkTalk(const Person& p) const {
  const int a = age(p), years = trueAge(p); const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 911u + 5u); const bool alt = s % 2;
  const Person *m = p.mother >= 0 ? &P(p.mother) : nullptr, *f = p.father >= 0 ? &P(p.father) : nullptr;
  if (a < 12) {
    if (m && f && m->folk != f->folk && !(bretonnian(m->folk) && bretonnian(f->folk))) return "Mother's " + anFolk(m->folk) + " and Father's " + anFolk(f->folk) + ". I'm " + anFolk(p.folk) + ". It's not complicated.";
    return p.folk == Folk::Human ? "I'm just ordinary. My friend says there's an elf in our family. I've looked at my ears a lot." : "I'm " + anFolk(p.folk) + ". What are you?";
  }
  std::string t;
  switch (p.folk) {
    case Folk::Human: t = alt ? "Human, as far as anyone admits. There's an elf a few graves back. My grandmother used to say so when she was cross with my grandfather." : "Human. Both sides. In Bretonnia you have to say it quickly or somebody shows you a portrait with ears."; break;
    case Folk::HalfElf: t = alt ? "\"Which side are you on?\" I've been asked it all my life. This side. The side with my house on it." : "Everton says I'm coarse, and Nordheim says I'm soft. Here I'm just late with the rent."; break;
    case Folk::HighElf: t = alt ? "I miss the sound of the glass leaves. I don't miss being corrected about them." : "My people remember everything, and tell you about it. I came here to be somewhere that forgets."; break;
    case Folk::WoodElf: t = alt ? "There's a tree at home that was planted when I was born. I think about whether it's taller than me yet. It is." : "Your forest is very tidy. I don't mean it as praise."; break;
    case Folk::DarkElf: t = alt ? p.family + " was an ancestor. They lent me the name, and I met them when I was sixteen. Very disappointed in my handwriting." : "People here ask if I talk to the dead. Everybody talks to the dead. We wait for the answer."; break;
    case Folk::Dwarf: t = alt ? "I got my second hammer at thirty. That's young. My mother thought it was indecent." : "You ask if a thing's solid, and the other one says solid, and that's good manners. Up here they tell you about the weather."; break;
    case Folk::Halfling: t = alt ? "People trust a halfling. I've never found out why, and I've never told them to stop." : "We bake. Not all of us, they say. I've not met the other ones."; break;
    case Folk::Gnome: { static const char* const nth[] = {"Second", "Third", "Fourth", "Ninth"}; t = "It's " + p.given + " to my friends. On a patent it's " + p.given + (std::string("aeiouy").find(p.given.back()) != std::string::npos ? (p.female ? "belina " : "bert ") : p.female ? "elina " : "erton ") + p.family + " the " + nth[s % 4] + ". " + (alt ? "I've never been let into the powder store. I've asked nicely." : "One day one of my machines will fly. One of them already has, but it wasn't meant to."); break; }
    case Folk::Orc: t = alt ? "People hear orc and count the spoons. I herd. I cook. My mother's stew has ended more fights than any watchman." : "We carry our mother's name, so you always know who to complain to."; break;
    case Folk::HalfOrc: t = alt ? "In Nordheim nobody asks who your parents were. They ask if you can lift the other end." : "Some folk see half of me and run. The other half's very good with children."; break;
    case Folk::Goblin: t = alt ? "I wasn't always " + p.given + ". I got bored. Ask me again next year." : "Before you ask, no, I haven't seen your chicken. I did see a chicken."; break;
    case Folk::Beastfolk: t = alt ? p.family + " taught me. You take your teacher's name when you come of age, so people know whose fault you are." : "In Qa'iri they'd bow to me. Here they stare at my ears. I think I prefer the staring. Less is expected."; break;
    case Folk::Lizardfolk: t = "I'm called " + p.family + " because that's how things were when I hatched. "; if (years >= 65) t += "I was born owned. I was " + std::to_string(years - (dateOf(now_).year - lore::kFreed)) + " when it ended. They gave us the day off, and then they gave us the rest."; else t += alt ? "My grandmother remembered the chain. I remember her telling it. That's how it stays true." : "Year " + std::to_string(lore::kFreed) + " was when we were freed. People say it was long ago. Some of the ones who got rich on it still hold office."; break;
    default: break;
  }
  const int concord = dateOf(now_).year;
  if (years > concord + 18) t += " I'm " + std::to_string(years) + ". I remember when there was no Concord. People said it wouldn't last, and then they died, and it did.";
  else if (years > 110) t += " I'm " + std::to_string(years) + ", since you're too polite to ask.";
  if (p.partner >= 0 && P(p.partner).folk != p.folk && p.bond == Bond::Married && !(bretonnian(p.folk) && bretonnian(P(p.partner).folk))) {
    const Person& q = P(p.partner); const bool outlive = folkInfo(p.folk).pace > folkInfo(q.folk).pace * 2, left = folkInfo(q.folk).pace > folkInfo(p.folk).pace * 2;
    t += " " + q.given + "'s " + anFolk(q.folk) + ". " + (outlive ? "I know how it ends. I'd still choose it." : left ? "They'll be young when I'm gone. We don't talk about it on good days." : kind_ == SiteKind::Village ? "They talked about the wedding for a year. Then a stranger said something, and the whole village went for them." : kind_ == SiteKind::City ? "Nobody in a city has time to mind." : "People have got used to it. So have we.");
  }
  return t;
}

}  // namespace hz
