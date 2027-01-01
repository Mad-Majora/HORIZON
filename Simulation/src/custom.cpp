// Customs. What they are is a table; who keeps them, and what it does to people, is below.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
const Ways kWays[] = {
  {"Good road.", "Keep your lamp lit.", "gate-opener", "When a child comes, we light a lamp in the window for nine nights, so they know which house is theirs.", "At sixteen you carry a lamp to the temple yourself. You practise the walk for weeks, and it goes out anyway.", "We court, we marry, we hold grudges about the seating.",
   "Fiddle, pipe and lute. And the choir, when the temple's cold enough to make them stand close.", "In ours, they come home, and nobody believes a word of it.", "Barley stew, apples, and beer you could stand a spoon in."},
  {"Still breathing?", "So far.", "warm-handed", "You show a baby the snow. First thing. So it knows.", "You're grown after your first winter hunt, or your first good story. I'd recommend the story.", "We exchange weapons. I was given an axe. I still use it.",
   "Deep voices and drums, and a harp you play with a bow. You don't listen to it. You join in.", "In ours, they come home in time for supper. It was a cold walk, and they say so.", "Smoked fish, rye, and butter on everything. Everything."},
  {"Your health and your papers.", "Your health and your papers.", "unlisted", "Your name goes in the city book. If it doesn't, you'll hear about it all your life.", "You get a ring.", "There's a contract. Then there's a dinner about the contract.", "Trumpets for the state. One reed flute, in the evening, for everybody else.", "In ours, they come home.", "Olives, flatbread, sharp cheese, and wine with water in it."},
  {"What's it worth?", "Good road.", "dry", "A coin put by on every birthday.", "At sixteen you spend all your birthday coins in one day. You have to.", "You haggle over the price of the bride. It's a joke. The longer it takes, the better.", "Hand drums and oud, and clapping that gets faster until somebody falls over.", "In ours, they come home with something to sell.", "Lamb, dates, mint tea."},
  {"My dead greet yours.", "My dead greet yours.", "nobody will call you back", "An ancestor is asked to lend the child their name. Asked. They can say no.", "At sixteen you meet whoever lent you the name. You dress up for it.", "We invite the grandparents. All of them, living or not.",
   "Low horns, and long chants in two halves. The other half is sung by the dead.", "In ours, they come home two hundred years late, and sing the rest of it themselves.", "Fried mushrooms, blackbread and beetle honey."},
  {"I see you.", "I see you.", "loud-foot", "We plant a tree the day you're born.", "You're grown when you can climb your own tree to the top.", "We plant a tree, and both of us water it. You can tell a lot about a marriage from the tree.",
   "Wooden flutes, and a drum that goes like a heart.", "In ours, they come home from the other side. They walked all the way round.", "Venison, squash, whatever berries the birds left."},
  {"May it open.", "May it open.", "you learned nothing, and slowly", "You put a tray of things in front of the child and see what it takes. Nobody helps. Everybody helps.", "You take your teacher's name when you come of age.", "Most people marry their own kind. Cities stop noticing. I stopped asking.",
   "Strings that bend, and bells, and songs that last all night.", "In ours, they come home, and then they go again. It doesn't really end.", "Rice, lentils, mango, and pepper that makes visitors cry."},
  {"Solid?", "Solid.", "sandstone", "They make you a small hammer before they've thought of a name.", "You get a bigger hammer at thirty. That's young.", "You forge the ring together. If it cracks, you wait a year and try again. Nobody says anything. Everybody knows.",
   "Hammers, in rhythm, and voices lower than you'd think a chest could hold.", "In ours, they come home and say it wasn't solid.", "Goat, barley cakes, and beer older than I am."},
  {"Free water.", "Free water.", "chain-seller", "The eggs get introduced to the water. So do the babies. It's only polite.", "You take a second name when you're grown.", "It's easy to marry, and easy to stop. So the ones who stay mean it.",
   "Clay whistles and shells, and rain, on purpose.", "In ours, they are still walking, and no one may tell them to stop.", "Maize cakes, river fish, and chocolate as bitter as the truth."},
  {"How long it has been.", "Good road.", "how quick you are", "There's a party. Then there's one every year for a hundred years. Then, mercifully, fewer.", "There's a party every year for a hundred years. Nobody has ever told me which one made me grown.", "If you marry somebody who isn't an elf, they write it in a separate book. Some of us would like to burn it.",
   "Glass and harps, and silence, used very deliberately.", "In ours, they come home, and everybody they knew is still there. It's sadder than it sounds.", "Very small, very beautiful food. Then a second dinner, at home."},
};
static_assert(sizeof(kWays) / sizeof(kWays[0]) == static_cast<size_t>(Culture::Count));
constexpr size_t ix(int i) { return static_cast<size_t>(i); }
std::string nth(const std::vector<std::string>& v, uint64_t s) { return v[static_cast<size_t>(s % v.size())]; }
std::string low(std::string s) { if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] + 32); return s; }
std::string up(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
int yearsGrown(Folk f) { return cultureOf(f) == Culture::Aetherhold ? 30 : 16; }
}  // namespace

const Ways& waysOf(Culture l) { return kWays[l < Culture::Count ? static_cast<size_t>(l) : 0]; }
Culture cultureOf(Folk f) {
  switch (f) {
    case Folk::HighElf: return Culture::Everton; case Folk::WoodElf: return Culture::Hyboria; case Folk::DarkElf: return Culture::Shadowvale; case Folk::Dwarf: return Culture::Aetherhold;
    case Folk::Orc: case Folk::HalfOrc: return Culture::Nordheim; case Folk::Beastfolk: return Culture::Qairi; case Folk::Lizardfolk: return Culture::Genas; default: return Culture::Bretonnia;  // halflings, gnomes and goblins have lived here longer than most
  }
}
const char* festivalName(Season s) { static const char* const f[] = {"the Blossom Fair", "the Midsummer Feast", "the Harvest Home", "Longnight"}; return f[static_cast<size_t>(s) % 4]; }
const char* contestName(Contest c) { static const char* const n[] = {"the horse race", "the wrestling", "the dice", "the storytelling", "the music", "the mages' duel"}; return n[c < Contest::Count ? static_cast<size_t>(c) : 0]; }

// ---------------------------------------------------------------- births, and growing up

bool Town::windowLamp(Id home) const {
  if (home < 0 || home >= static_cast<Id>(places_.size()) || L(home).household < 0) return false;
  for (Id m : households_[static_cast<size_t>(L(home).household)].members) { const Person& p = P(m); if (p.alive && today() - p.birthDay < 9 && cultureOf(p.folk) == Culture::Bretonnia) return true; }
  return false;
}

// Two evenings after the birth, whoever loves the parents comes round.
void Town::welcomeChild(Id child, Id mother) {
  const Id home = P(child).household >= 0 ? houseOf(P(child)).home : None; if (home < 0 || !L(home).usable()) return;
  const Minute start = now_ - now_ % kDay + 2 * kDay + hm(17); gatherings_.push_back({GatherKind::Naming, home, start, start + 120, child, mother, false});
}

void Town::comeOfAge(Person& p) {
  const int lived = today() - p.birthDay; if (lived == 16 * kDaysPerYear) chooseGod(p);
  if (lived == yearsGrown(p.folk) * kDaysPerYear) noteLife(p.id, happen(Ev::LampCarried, p.id, None, p.act.place, static_cast<float>(shownGod(p)), 0));
}

std::string Town::grownText(const Event& e, const std::string& who) const {
  const bool me = who == "I", you = who == "You" || who == "you"; const std::string own = me ? "my" : you ? "your" : "their", them = me ? "me" : you ? "you" : "them";
  const Culture l = e.a >= 0 ? cultureOf(P(e.a).folk) : Culture::Bretonnia; const int k = e.id % 3;
  switch (l) {
    case Culture::Nordheim: return who + (k ? " came back from a first winter hunt, which settles it" : " told a story good enough to come of age by");
    case Culture::Shadowvale: return who + " met the ancestor who lent " + them + " a name";
    case Culture::Hyboria: return who + " climbed to the top of " + own + " own tree, and came down grown";
    case Culture::Qairi: return who + " came of age, and took " + own + " teacher's name";
    case Culture::Aetherhold: return who + " got a second hammer, a bigger one, for coming of age";
    case Culture::Genas: return who + " came of age, and took a second name";
    case Culture::Everton: return who + " had the sixteenth of a hundred parties";
    default: return who + " carried a lamp to the temple, for " + lore::godFull(static_cast<int>(e.amount));
  }
}

std::string Town::namingText(const Event& e, const std::string& who) const {
  const std::string whom = who == "I" ? "me" : who == "You" ? "you" : who;
  const Culture l = e.a >= 0 ? cultureOf(P(e.a).folk) : Culture::Bretonnia; static const char* const tray[] = {"a spoon", "a small bell", "a coin", "somebody's shoe", "a pen", "a wooden horse"};
  switch (l) {
    case Culture::Nordheim: return who + (dateOf(e.t).season == Season::Winter ? " was shown the snow" : " was promised the snow, as soon as there is any");
    case Culture::Shadowvale: return "An ancestor was asked to lend " + whom + " a name, and agreed";
    case Culture::Hyboria: return "A tree was planted for " + whom;
    case Culture::Qairi: return who + " was offered a tray of things, and chose " + tray[e.id % 6];
    case Culture::Aetherhold: return "A very small hammer was made for " + whom;
    case Culture::Genas: return who + " was introduced to the water";
    case Culture::Everton: return who + " was given the first of a hundred parties";
    default: return "People came to see " + whom + ", and the lamp in the window";
  }
}

// What the couple do, when it is not what everybody here does.
std::string Town::weddingWay(const Event& e) const {
  if (e.a < 0 || e.b < 0) return "";
  const Culture x = cultureOf(P(e.a).folk), y = cultureOf(P(e.b).folk); const Culture l = x == Culture::Bretonnia ? y : y == Culture::Bretonnia || e.id % 2 ? x : y;
  switch (l) {
    case Culture::Nordheim: return ", and gave each other axes"; case Culture::Shadowvale: return ", with every grandparent invited, living or not"; case Culture::Hyboria: return ", and planted a tree";
    case Culture::Aetherhold: return ", with a ring they had forged together"; case Culture::Exalia: return ", after a good deal of haggling"; default: return "";
  }
}

// A dwarf couple forge their ring together. If it cracks, they wait a year.
bool Town::ringCracks(const Gathering& g) {
  if (cultureOf(P(g.a).folk) != Culture::Aetherhold || cultureOf(P(g.b).folk) != Culture::Aetherhold || P(g.a).player || P(g.b).player) return false;
  for (const LifeNote& n : P(g.a).life) if (const Event* e = findEvent(n.event); e && e->kind == Ev::RingCracked && (e->a == g.b || e->b == g.b)) return false;  // it has happened to them once already
  if (!rng_.chance(0.15f)) return false;
  const int32_t e = happen(Ev::RingCracked, g.a, g.b, g.place, 0, 1); witness(e, g.place); noteLife(g.a, e); noteLife(g.b, e); P(g.a).bondDay = P(g.b).bondDay = today() + kDaysPerYear - 23;  // the longest anybody stays betrothed is thirty days from here
  gatherings_.push_back({GatherKind::Wedding, g.place, g.start + kDaysPerYear * static_cast<Minute>(kDay), g.end + kDaysPerYear * static_cast<Minute>(kDay), g.a, g.b, false}); return true;
}

// Who came, and who did not.
void Town::headCount(const Gathering& g) {
  if (player_ < 0 || g.a == player_ || g.b == player_ || P(player_).away || !P(player_).inTown) return;
  const bool there = P(player_).act.place == g.place;
  for (Id who : {g.a, g.b}) {
    std::vector<Id> minds; if (who < 0) continue;
    if (g.kind == GatherKind::Funeral || !P(who).alive) { for (const Person& q : people_) if (resident(q) && related(q, P(who))) minds.push_back(q.id); } else minds.push_back(who);
    for (Id i : minds) { if (ageOn(P(i), today()) < 10) continue; const Rel* old = findRel(i, player_); const bool knows = old && old->familiarity > 15; if (!there && !(old && old->affection > 38)) continue; if (there && !knows && g.kind != GatherKind::Funeral) continue;
      Rel& r = rel(i, player_); r.affection = clampf(r.affection + (there ? 7.0f : -5.0f), -100, 100); r.trust = clampf(r.trust + (there ? 4.0f : -3.0f), -100, 100); r.familiarity = clampf(r.familiarity + (there ? 6.0f : 0.0f), 0, 100); }
  }
}

// ---------------------------------------------------------------- what they say

std::string Town::customTalk(const Person& p) const {
  const int a = age(p); const Ways& w = waysOf(cultureOf(p.folk)); const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 271u + static_cast<uint64_t>(today()) * 3u); const Date d = dateOf(now_);
  const Gathering *feast = nullptr, *wed = nullptr; for (const Gathering& g : gatherings_) { if (g.kind == GatherKind::Festival && !feast) feast = &g; if (g.kind == GatherKind::Wedding && !wed && g.a != p.id && g.b != p.id && g.start - now_ < 20 * kDay) wed = &g; }
  if (feast && now_ >= feast->start) return a < 14 ? "I've had four cakes. Don't tell anyone. I'm going to have another one." : nth({"Talk later! Listen to that. Have you put your name down for anything?", "You can't stand still at " + std::string(festivalName(d.season)) + ". It's bad manners.", "I said I'd only stay an hour. I said that three hours ago."}, s);
  if (feast) return a < 14 ? "It's " + std::string(festivalName(d.season)) + " tomorrow and I'm NOT going to sleep." : "It's " + std::string(festivalName(d.season)) + " tomorrow. Be in the " + low(placeKindName(L(feast->place).kind)) + " by three, or you'll get no seat.";
  if (p.household >= 0) for (Id m : houseOf(p).members) if (P(m).alive && today() - P(m).birthDay < 9) return std::string("There's a baby in the house. I've not slept since. ") + w.birth;
  if (a < 14) return s % 2 ? "My favourite is the festivals. All of them. Which one is next?" : "You're not allowed to say gate-opener. I'm only telling you which word it is so you don't say it.";
  if (customs_) for (const Oath& o : customs_->kin) if (o.a == p.soul || o.b == p.soul) { const Id q = localOf(o.a == p.soul ? o.b : o.a); if (q >= 0 && s % 2) return P(q).given + (q == player_ ? "? You and I swore it" : " and I swore it") + ", in front of a witness. That's blood, as far as the law goes. Further, as far as I go."; }
  if (wed && s % 3 == 0) return P(wed->a).given + " and " + P(wed->b).given + " are getting married on Restday. " + (cultureOf(P(wed->a).folk) == Culture::Aetherhold && cultureOf(P(wed->b).folk) == Culture::Aetherhold ? "If the ring holds. They forge it together, and sometimes it cracks, and then you wait a year." : "You should come. It's rude to hear about it and not come.");
  const std::string home = cultureOf(p.folk) == Culture::Bretonnia ? "" : "Where my people come from? ";
  switch ((s >> 8) % 6) {
    case 0: return home + w.birth; case 1: return home + w.grown; case 2: return home + w.wed; case 3: return home + w.food;
    case 4: return "You know \"Over the Edge of It\"? Everybody does. Somebody walks to the horizon to see what's there. Every land has its own last verse. " + std::string(w.verse);
    default: return home + w.music;
  }
}

// ---------------------------------------------------------------- festivals

struct Revel {
  Region& r; Customs& w; Rng rng;
  explicit Revel(Region& q) : r(q), w(*q.customs_), rng(0) { rng.s = w.dice; }
  ~Revel() { w.dice = rng.s; }
  Revel(const Revel&) = delete; Revel& operator=(const Revel&) = delete;

  static const Gathering* feast(const Town& c) { for (const Gathering& g : c.gatherings_) if (g.kind == GatherKind::Festival && g.held && c.now_ <= g.end) return &g; return nullptr; }
  bool held(int t, Contest k) const { const int32_t day = static_cast<int32_t>(r.now_ / kDay); for (size_t i = w.wins.size(); i-- > 0 && w.wins[i].day == day;) if (w.wins[i].town == t && w.wins[i].what == k) return true; return false; }
  const Mage* mage(const Person& p) const { const Mage* m = r.magic_->find(p.soul); return m && m->renown == Renown::Known ? m : nullptr; }
  bool keen(const Town& c, const Person& p, Contest k) const {  // who would put their name down
    const int a = c.age(p); const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 53u + static_cast<uint64_t>(k)); const BizKind b = p.business >= 0 ? c.B(p.business).kind : BizKind::Count;
    if (p.illness > 0.2f || p.injury > 0.3f || a < 14) return false;
    switch (k) {
      case Contest::Race: return a < 55 && p.trait[Courage] > 0 && (b == BizKind::Pasture || b == BizKind::Farm || b == BizKind::Watch || s % 12 == 0);
      case Contest::Bout: return a >= 16 && a < 50 && p.trait[Courage] > 0.15f && s % 4 == 0;
      case Contest::Dice: return a >= 18 && (p.hobby == Hobby::Dice || s % 12 == 0);
      case Contest::Story: return p.trait[Sociability] + p.trait[Openness] > 0.5f && s % 5 == 0;
      case Contest::Music: return p.hobby == Hobby::Fiddle || p.hobby == Hobby::Singing;
      default: return mage(p) != nullptr;
    }
  }
  float form(const Town& c, const Person& p, Contest k) {  // how well they do tonight
    const float luck = rng.bell() * 0.35f, own = static_cast<float>(mix64(static_cast<uint64_t>(p.soul) * 97u + static_cast<uint64_t>(k)) % 1000) * 0.001f; const int a = c.age(p);
    if (p.player) { const float art = w.knack[static_cast<size_t>(k)] * 0.018f; switch (k) { case Contest::Dice: return luck * 2.2f + 0.2f; case Contest::Story: return 0.25f + art + std::min(0.5f, static_cast<float>(p.life.size()) * 0.03f) + luck; case Contest::Duel: { float best = 0; for (float x : r.magic_->known) best = std::max(best, x); return best * 0.016f + luck; } default: return 0.3f + art + luck; } }
    switch (k) {
      case Contest::Race: return own + p.trait[Courage] * 0.4f + (p.business >= 0 && c.B(p.business).kind == BizKind::Pasture ? 0.3f : 0.0f) + luck;
      case Contest::Bout: return own * 0.6f + p.trait[Courage] * 0.5f + folkInfo(p.folk).height * 0.5f - std::max(0.0f, static_cast<float>(a - 32)) * 0.03f + luck;
      case Contest::Dice: return luck * 2.2f + 0.2f;
      case Contest::Story: return own + p.trait[Openness] * 0.3f + p.trait[Sociability] * 0.3f + static_cast<float>(std::min(a, 70)) * 0.006f + luck;
      case Contest::Music: return own + p.trait[Openness] * 0.3f + p.trait[Diligence] * 0.2f + luck;
      default: { const Mage* m = mage(p); return (m ? m->power : 0) * 0.016f + luck; }
    }
  }

  void hold(int t, Contest k, const Gathering& g) {
    Town& c = r.at(t); std::vector<Id> in; const int32_t day = static_cast<int32_t>(r.now_ / kDay);
    for (const Person& p : c.people_) if (c.awakeHere(p, g.place) && (p.player ? w.entered[static_cast<size_t>(k)] == day && t == r.player_ : keen(c, p, k))) in.push_back(p.id);
    if (in.size() < 2) return;
    if (in.size() > 12) { const bool me = c.player_ >= 0 && std::find(in.begin(), in.end(), c.player_) != in.end(); while (in.size() > 12) { const size_t i = ix(rng.below(static_cast<int>(in.size()))); if (!(me && in[i] == c.player_)) in.erase(in.begin() + static_cast<std::ptrdiff_t>(i)); } }
    Id best = None; float top = -1e9f; for (Id i : in) { const float f = form(c, c.P(i), k); if (f > top) { top = f; best = i; } if (k == Contest::Bout && !c.P(i).player) { const float knock = rng.unit() * 0.12f; c.P(i).injury = std::min(0.6f, c.P(i).injury + knock); } }
    Person& p = c.P(best); const float prize = std::min(k == Contest::Dice ? 8.0f * static_cast<float>(in.size()) : 20.0f, k == Contest::Dice ? 1e6f : std::max(0.0f, c.treasury_));
    if (k == Contest::Dice) { float pot = 0; for (Id i : in) { float& coin = c.houseOf(c.P(i)).coin; const float s = std::min(8.0f, std::max(0.0f, coin)); coin -= s; pot += s; } c.houseOf(p).coin += pot; } else { c.treasury_ -= prize; c.houseOf(p).coin += prize; }
    const int32_t e = c.happen(Ev::Won, best, None, g.place, static_cast<float>(k), 1); c.noteLife(best, e); c.witness(e, g.place); p.joy = 100; p.mood = clampf(p.mood + 12, -100, 100);
    for (Id i : in) if (i != best) { Rel& l = c.rel(i, best); l.respect = clampf(l.respect + 4, -100, 100); l.familiarity = clampf(l.familiarity + 4, 0, 100); }
    w.wins.push_back({day, static_cast<int16_t>(t), k, p.soul, static_cast<uint8_t>(in.size()), c.fullName(best)}); if (w.wins.size() > 240) w.wins.erase(w.wins.begin());
    if (c.player_ >= 0 && std::find(in.begin(), in.end(), c.player_) != in.end()) { float& n = w.knack[static_cast<size_t>(k)]; n = std::min(100.0f, n + 5 + (100 - n) * 0.04f); if (best == c.player_) ++w.won[static_cast<size_t>(k)]; }
  }

  void hourly(int hour) {
    if (hour >= 16 && hour <= 20) for (int t = 0; t < r.size(); ++t) if (const Gathering* g = feast(r.town(t))) { const Gathering copy = *g; for (int k = 0; k < kContests; ++k) if (contestHour(static_cast<Contest>(k)) == hour && !held(t, static_cast<Contest>(k)) && !(k == 0 && dateOf(r.now_).season == Season::Winter)) hold(t, static_cast<Contest>(k), copy); }
    if (hour == 21 && dateOf(r.now_).weekday == kRestDay) for (int t = 0; t < r.size(); ++t) {  // now and then, two friends swear themselves kin
      Town& c = r.at(t); if (!rng.chance(0.02f + 0.04f * c.scale_)) continue; const size_t n = c.people_.size(), from = ix(rng.below(static_cast<int>(n)));
      for (size_t j = 0; j < n; ++j) { Person& p = c.people_[(from + j) % n]; if (!c.resident(p) || c.age(p) < 18) continue; const Rel* x = nullptr; for (const Rel& q : p.rels) if (q.affection > 70 && q.trust > 45 && q.attraction < 30 && c.resident(c.P(q.other)) && c.age(c.P(q.other)) >= 18 && p.partner != q.other && !c.related(p, c.P(q.other))) { const Rel* back = c.findRel(q.other, p.id); if (back && back->affection > 65) { x = &q; break; } } if (x) { swear(c, p.id, x->other); break; } }
    }
  }
  void swear(Town& c, Id a, Id b) { w.kin.push_back({c.P(a).soul, c.P(b).soul, static_cast<int32_t>(r.now_ / kDay)}); if (w.kin.size() > 400) w.kin.erase(w.kin.begin()); const int32_t e = c.happen(Ev::SwornKin, a, b, c.P(a).act.place, 0, 1); c.noteLife(a, e); c.noteLife(b, e); c.witness(e, c.P(a).act.place); }
  std::vector<Id> crowd(const Town& c, Id place, int from) const { std::vector<Id> v; for (const Person& p : c.people_) if (!p.player && c.awakeHere(p, place) && c.age(p) >= from) v.push_back(p.id); return v; }
};

void Region::openCustoms(uint64_t seed) { customs_ = std::make_unique<Customs>(); customs_->dice = mix64(seed ^ 0x435553544fULL); customs_->heard.assign(towns_.size(), 0); for (int32_t& d : customs_->entered) d = -1; for (auto& t : towns_) t->customs_ = customs_.get(); }
void Region::revels(int hour) { Revel v(*this); v.hourly(hour); }

// ---------------------------------------------------------------- what the player can do

const Gathering* Region::festivalNow(int t) const { return t >= 0 && t < size() ? Revel::feast(town(t)) : nullptr; }

int Region::festivalDays(Season* which) const {  // until the next one; they fall on the same days everywhere
  const Date d = dateOf(now_); for (int i = 0; i < 2 * kDaysPerSeason + 1; ++i) { const Date q = dateOf(now_ - now_ % kDay + i * static_cast<Minute>(kDay)); if (q.dayOfSeason == festivalDay(q.season) && !(i == 0 && d.minute >= hm(21))) { if (which) *which = q.season; return i; } } return -1;
}

std::vector<Invite> Region::invitations() const {
  std::vector<Invite> out; if (player_ < 0 || outside_) return out; const Town& c = town(player_); const Id me = c.player_; if (me < 0) return out;
  for (size_t i = 0; i < c.gatherings_.size(); ++i) {
    const Gathering& g = c.gatherings_[i]; if (g.kind == GatherKind::Meeting || now_ > g.end - 10 || g.start - now_ > 21 * static_cast<Minute>(kDay)) continue; Invite v{static_cast<int>(i), g.kind, g.place, g.a, g.b, g.start, g.end, false};
    float tie = g.kind == GatherKind::Festival || g.kind == GatherKind::Trial ? 100.0f : 0.0f;
    for (Id who : {g.a, g.b}) if (who >= 0) { if (who == me) tie = 100; if (const Rel* l = c.findRel(who, me)) tie = std::max(tie, l->affection); if (c.related(c.P(who), c.P(me))) tie = 100; if (!c.P(who).alive) if (const Rel* l = c.findRel(me, who)) tie = std::max(tie, l->familiarity); }
    if (tie < 18) continue;
    v.close = g.kind != GatherKind::Festival && g.kind != GatherKind::Trial && tie > 38; out.push_back(v);
  }
  std::sort(out.begin(), out.end(), [](const Invite& a, const Invite& b) { return a.start != b.start ? a.start < b.start : a.index < b.index; }); return out;
}

DeedResult Region::attend(int index) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "You would have to be in town."}; Town& c = at(player_); if (index < 0 || index >= static_cast<int>(c.gatherings_.size())) return {false, "That is over."};
  const Gathering g = c.gatherings_[ix(index)]; if (now_ > g.end - 10) return {false, "That is over."}; if (g.start - now_ > hm(5)) return {false, "It isn't for a while yet. Come back on the day."};
  const auto there = [&] { if (c.P(c.player_).act.place == g.place) return true; return c.placed_ ? c.placePlayer(g.place) : c.goTo(g.place).ok; };
  if (!there()) return {false, "You can't get there."};
  const int stay = g.kind == GatherKind::Trial ? 60 : 20; size_t full = 0; if (now_ < g.start + stay) { sync(); if (g.kind == GatherKind::Trial && now_ < g.start + 30) { advance(static_cast<int>(g.start + 30 - now_)); full = Revel(*this).crowd(c, g.place, 0).size(); } if (now_ < g.start + stay) advance(static_cast<int>(g.start + stay - now_)); } else advance(g.kind == GatherKind::Trial ? 5 : 30);
  if (!there()) return {false, "You can't get there."};
  const size_t n = std::max(full, Revel(*this).crowd(c, g.place, 0).size()); const std::string many = n > 60 ? "Half of " + c.name() + " is here. " : n > 12 ? "It is crowded, and warm, and loud. " : n > 2 ? "There are a few of you. " : "Hardly anybody came. ";
  const auto nm = [&](Id i) { return i == c.player_ ? std::string("you") : c.P(i).given; }; Person& me = c.P(c.player_); if (g.kind != GatherKind::Trial) me.joy = clampf(me.joy + 15, 0, 100);
  switch (g.kind) {
    case GatherKind::Trial: { const Case* k = justice_->find(g.ref); return {true, (n > 20 ? "There is nowhere left to sit. " : n > 5 ? "The benches are half full, and everybody is whispering. " : "Hardly anybody came. ") + (k && !k->account.empty() ? k->account : std::string("The accused never came in, and after a while they sent everybody home."))}; }
    case GatherKind::Festival: return {true, many + "Somebody puts a cup in your hand before you have said hello."};
    case GatherKind::Wedding: { if (g.a < 0 || g.b < 0) return {true, many}; for (const Event& e : c.events_) if (e.kind == Ev::RingCracked && e.a == g.a && e.b == g.b && now_ - e.t < kDay) return {true, many + "They hold up the ring, and there is a line across it. Nobody speaks. A year, then. The dwarves go home, and everybody else pretends the food is for something."}; return {true, many + up(nm(g.a)) + " and " + nm(g.b) + (c.P(g.a).partner == g.b && c.P(g.a).bond == Bond::Married ? " are married. Somebody's uncle cries first, and then it is allowed." : " are nowhere to be seen, and after a while people start to go home.")}; }
    case GatherKind::Funeral: return {true, many + "People say what they remember about " + nm(g.a) + ". Most of it is true. " + (n > 2 ? "On the way back, somebody takes your arm." : "You stay until the earth is flat.")};
    case GatherKind::Naming: { for (const Event& e : c.events_) if (e.kind == Ev::Named && e.a == g.a) return {true, many + c.describe(e) + "."}; return {true, many + "You are allowed to hold the baby. It looks at you as if you owe it money."}; }
    default: return {true, many};
  }
}

std::string Region::contestRefusal(Contest k) const {
  if (k >= Contest::Count) return "Nobody is holding that.";
  if (player_ < 0 || outside_ || depths_->inside >= 0) return "You would have to be in town.";
  const Town& c = town(player_); const Gathering* g = Revel::feast(c); if (!g) return "There is no festival today.";
  const int hour = static_cast<int>(now_ % kDay) / 60; if (k == Contest::Race && dateOf(now_).season == Season::Winter) return "Nobody races horses on ice. Not twice."; if (hour >= contestHour(k)) return "That is over for this year.";
  if (k == Contest::Duel) { float best = 0; for (float x : magic_->known) best = std::max(best, x); if (best < 5) return "You would need some magic."; } if (k == Contest::Dice && c.houseOf(c.P(c.player_)).coin < 8) return "It costs eight coins to sit down."; if (c.outcast()) return "They won't write your name down."; return "";
}

DeedResult Region::compete(Contest k) {
  sync(); if (const std::string no = contestRefusal(k); !no.empty()) return {false, no}; Town& c = at(player_); const Gathering g = *Revel::feast(c); const int32_t day = static_cast<int32_t>(now_ / kDay);
  if (c.P(c.player_).act.place != g.place) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(g.place), ""} : c.goTo(g.place); if (!go.ok) return go; sync(); if (const std::string no = contestRefusal(k); !no.empty()) return {false, no}; }
  customs_->entered[static_cast<size_t>(k)] = day; advance(static_cast<int>(now_ - now_ % kDay + contestHour(k) * 60 - now_)); const int t = player_; advance(10);
  for (size_t i = customs_->wins.size(); i-- > 0;) { const Win& v = customs_->wins[i]; if (v.day != day || v.town != t || v.what != k) continue; const bool me = v.soul == kPlayerSoul; const std::string field = std::to_string(static_cast<int>(v.field)) + " of you. ", who = v.name;
    switch (k) {
      case Contest::Race: return {me, field + (me ? "You are ahead at the bridge and you don't look back, and then there is no one left to look back at. You win." : "Your horse has its own opinion about the second corner. " + who + " wins.")};
      case Contest::Bout: return {me, field + (me ? "The last one goes over your hip and lands like a dropped cupboard. You win." : "You are doing well until you are looking at the sky. " + who + " helps you up, and wins.")};
      case Contest::Dice: return {me, field + (me ? "The dice love you tonight. You take the whole pot." : "You put down eight coins and never see them again. " + who + " takes the pot.")};
      case Contest::Story: return {me, field + (me ? "Halfway through, you notice that nobody is drinking. They want to know what happened. So do you. You win." : "Yours is good. Then " + who + " stands up, and you forget that you had one. " + who + " wins.")};
      case Contest::Music: return {me, field + (me ? "They sing the last verse with you, every one of them, in a different version. You win." : "You lose the tune once, and find it again. " + who + " never lost it. " + who + " wins.")};
      default: return {me, field + (me ? "Threads of colour cross over the square, and everyone breathes in at once. Theirs go out first. You win." : "It is beautiful, people tell you afterwards. You mostly saw the ground. " + who + " wins.")};
    } }
  return {false, "Nobody else puts their name down, so there is no contest."};
}

std::string Region::showRefusal(Contest k) const {
  if (k != Contest::Story && k != Contest::Music) return "That is not something you do for a crowd.";
  if (player_ < 0 || outside_ || depths_->inside >= 0) return "You would have to be in town.";
  const Town& c = town(player_); if (c.findPlace(PlaceKind::Tavern, None) < 0) return "There is no tavern here."; if (c.outcast()) return "They would put you out in the street.";
  const int hour = static_cast<int>(now_ % kDay) / 60; if (hour < 17 || hour > 22) return "The tavern fills up after five."; if (customs_->shown == static_cast<int32_t>(now_ / kDay)) return "You have had your turn tonight."; return "";
}

DeedResult Region::perform(Contest k) {
  sync(); if (const std::string no = showRefusal(k); !no.empty()) return {false, no}; Town& c = at(player_); const Id inn = c.findPlace(PlaceKind::Tavern, c.P(c.player_).act.place);
  if (c.P(c.player_).act.place != inn) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(inn), ""} : c.goTo(inn); if (!go.ok) return go; sync(); }
  const int t = player_; std::vector<Id> room; float quality = 0; { Revel v(*this); room = v.crowd(c, inn, 14); if (room.size() < 2) return {false, "There is nobody here to listen."}; quality = v.form(c, c.P(c.player_), k); }
  customs_->shown = static_cast<int32_t>(now_ / kDay); int32_t& heard = customs_->heard[ix(t)]; quality -= std::min(0.35f, static_cast<float>(heard) * 0.02f); ++heard; float& n = customs_->knack[static_cast<size_t>(k)]; n = std::min(100.0f, n + 2 + (100 - n) * 0.03f);
  float got = 0; for (Id i : room) { Person& p = c.P(i); p.joy = clampf(p.joy + 8 + quality * 14, 0, 100); Rel& l = c.rel(i, c.player_); l.affection = clampf(l.affection + quality * 3, -100, 100); l.respect = clampf(l.respect + quality * 3, -100, 100); l.familiarity = clampf(l.familiarity + 3, 0, 100); float& coin = c.houseOf(p).coin; const float give = quality > 0.25f ? std::min(coin * 0.02f, quality * 1.3f) : 0; if (give > 0) { coin -= give; got += give; } }
  c.houseOf(c.P(c.player_)).coin += got; advance(60); const std::string pay = got < 1 ? "" : " There " + std::string(got < 2 ? "is a coin" : "are " + std::to_string(static_cast<int>(got)) + " coins") + " in your hat.";
  const bool song = k == Contest::Music; return {true, quality > 1.0f ? (song ? "You finish, and there is a silence, and then there isn't." : "You stop, and someone says \"And then?\" in a small voice.") + pay : quality > 0.55f ? (song ? "By the third tune they are stamping, and not against you." : "They laugh where they should, and once where they shouldn't.") + pay : quality > 0.25f ? (song ? "Nobody throws anything." : "They listen, on the whole.") + pay : song ? "A dog joins in. It is better than you are." : "You forget who the murderer was. So does everybody else."};
}

DeedResult Region::dice(int stake, bool cheat) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "You would have to be in town."}; Town& c = at(player_); if (stake < 1 || stake > 100) return {false, "Between 1 and 100 coins."}; if (c.houseOf(c.P(c.player_)).coin < static_cast<float>(stake)) return {false, "You don't have that much."}; if (c.outcast()) return {false, "Nobody makes room for you."};
  const Gathering* f = Revel::feast(c); const Id inn = f ? f->place : c.findPlace(PlaceKind::Tavern, c.P(c.player_).act.place); if (inn < 0) return {false, "There is nowhere to play."}; if (c.P(c.player_).act.place != inn) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(inn), ""} : c.goTo(inn); if (!go.ok) return go; sync(); }
  Revel v(*this); Id foe = None; float keen = -1e9f; for (Id i : v.crowd(c, inn, 18)) { const Person& p = c.P(i); if (c.houseOf(p).coin < static_cast<float>(stake) * 3 || p.act.kind == Act::Work) continue; const Rel* l = c.findRel(i, c.player_); if (l && (l->trust < -30 || l->affection < -40)) continue; const float s = (p.hobby == Hobby::Dice ? 2.0f : 0.0f) + rng_.unit(); if (s > keen) { keen = s; foe = i; } }
  if (foe < 0) return {false, "Nobody here wants to play for that much."};
  Person& q = c.P(foe); float& art = customs_->knack[static_cast<size_t>(Contest::Dice)]; const float s = static_cast<float>(stake); std::string n = q.given; const bool hawk = q.hobby == Hobby::Dice;
  if (cheat && v.rng.chance((hawk ? 0.45f : 0.28f) * (1 - art * 0.007f))) {
    const float pay = std::min(c.houseOf(c.P(c.player_)).coin, s * 2); c.houseOf(c.P(c.player_)).coin -= pay; c.houseOf(q).coin += pay; const int32_t e = c.happen(Ev::Cheated, c.player_, foe, inn, s, 1); c.witness(e, inn); Rel& l = c.rel(foe, c.player_); l.trust = clampf(l.trust - 35, -100, 100); l.affection = clampf(l.affection - 20, -100, 100);
    return {false, n + " picks up your dice, and rolls a six. And another. And another. The room goes quiet. You pay double, and nobody will forget it."}; }
  const bool win = v.rng.chance(cheat ? 0.8f : hawk ? 0.46f : 0.5f); art = std::min(100.0f, art + (cheat ? 2.5f : 0.6f)); c.houseOf(c.P(c.player_)).coin += win ? s : -s; c.houseOf(q).coin += win ? -s : s; q.joy = clampf(q.joy + 6, 0, 100); Rel& l = c.rel(foe, c.player_); l.familiarity = clampf(l.familiarity + 4, 0, 100); l.affection = clampf(l.affection + 1, -100, 100); c.advance(20);
  return {win, win ? n + " looks at the dice as if they had been introduced. You win " + std::to_string(stake) + (stake == 1 ? " coin." : " coins.") : n + " sweeps up your " + std::to_string(stake) + (stake == 1 ? " coin" : " coins") + " without looking at them, which is worse."};
}

DeedResult Region::swearKin(Id who) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "You would have to be in town."}; Town& c = at(player_); if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_ || !c.P(who).alive || !c.P(who).inTown) return {false, "They are not here."};
  if (c.P(who).visitor) return {false, "Ask them when they are at home."};
  const DeedResult near = c.approach(who); if (!near.ok) return near; if (c.asleep(c.P(who))) return {false, c.P(who).given + " is asleep."}; const std::string n = c.P(who).given; if (c.age(c.P(who)) < 16) return {false, n + " is too young to swear to anything."};
  if (c.P(who).partner == c.player_) return {false, "You have already promised each other more than that."};
  if (c.related(c.P(who), c.P(c.player_))) return {false, "You are family already."};
  const Rel* l = c.findRel(who, c.player_); const float a = l ? l->affection : 0, t = l ? l->trust : 0;
  if (a < 60 || t < 35) return {false, a < 30 ? n + " waits for the end of the joke." : "\"That isn't a thing you say twice,\" " + n + " tells you. \"Ask me again when you're sure, and when I am.\""};
  { Revel v(*this); v.swear(c, c.player_, who); } for (Id x : {who, c.player_}) { Rel& r = c.rel(x, x == who ? c.player_ : who); r.affection = std::max(r.affection, 80.0f); r.trust = std::max(r.trust, 70.0f); } c.advance(30); return {true, "You say it in front of an oath-witness, who repeats it back to you without a word wrong. It is as binding as blood. " + n + " hits you on the arm, quite hard, and has to look at something else for a while."};
}

bool Region::customsSound() const {
  const Customs& w = *customs_; if (w.heard.size() != towns_.size() || w.wins.size() > 1000 || w.kin.size() > 1000) return false;
  for (int32_t h : w.heard) if (h < 0) return false;
  for (float k : w.knack) if (!(k >= 0 && k <= 100)) return false;
  for (const Win& v : w.wins) if (v.town < 0 || v.town >= size() || v.what >= Contest::Count) return false;
  return true;
}

}  // namespace hz
