// How the past reaches the present: whose grandchild everyone is, what each family
// says happened, and how today's quarrels become tomorrow's old stories.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
const char* const kEpithet[] = {"", " the Hard", " the Fair", " the Builder", " the Bold", " the Brief", " the Old", " the Wyrmslayer"};
using lore::kFoe;
const char* const kSick[] = {"the grey cough", "the sweating fever", "the red sleep"};
const char* const kBeast[] = {"wyrm", "black boar", "winter wolf"};
const char* const kOver[] = {"a boundary stone", "a broken betrothal", "the mill race", "an unpaid debt", "a stolen horse", "a drowned child", "a will nobody could read"};
const char* const kWorks[] = {"the temple", "the bridge", "the school", "the city walls", "the mill", "the hall"};
std::string cap(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string lowerFirst(std::string s) { if (s.rfind("The ", 0) == 0 || s.rfind("Some", 0) == 0) s[0] = static_cast<char>(s[0] + 32); return s; }
std::string num(int n) { static const char* const w[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"}; return n >= 0 && n <= 12 ? w[n] : std::to_string(n); }
std::string plural(const std::string& n) { const size_t k = n.size(); if (n[k - 1] == 's') return n; return n + ((k > 1 && n[k - 1] == 'h' && (n[k - 2] == 's' || n[k - 2] == 'c')) ? "es" : "s"); }
std::string people(int n) { return n == 1 ? "one person" : num(n) + " people"; }
}  // namespace

std::string History::lived(const Figure& f) const { return (f.born < 1 ? std::string("before ") + lore::kEra : std::to_string(f.born)) + " to " + (f.died ? std::to_string(f.died) : "?"); }

std::string History::nameOf(int32_t i, bool full) const {
  if (i < 0) return "somebody";
  const Figure& f = figures[static_cast<size_t>(i)]; return f.given + (full ? " " + houses[static_cast<size_t>(f.house)].name : "") + kEpithet[f.epithet];
}

std::string History::whyIt(const Past& e) const {
  const std::string at = e.place >= 0 ? places[static_cast<size_t>(e.place)].name : region, field = e.mark >= 0 ? marks[static_cast<size_t>(e.mark)].name : at;
  const std::string hs = e.house >= 0 ? houses[static_cast<size_t>(e.house)].name : "", rs = e.rival >= 0 ? houses[static_cast<size_t>(e.rival)].name : "";
  switch (e.kind) {
    case PastKind::Founded: return "the founding of " + at;
    case PastKind::HouseCame: return "the coming of the " + hs + " family";
    case PastKind::Crowned: return nameOf(e.who) + " taking the High Hall";
    case PastKind::Usurped: return "the seizing of the High Hall";
    case PastKind::Council: return "the end of the lords";
    case PastKind::War: return std::string("the war with ") + kFoe[e.shade % 5];
    case PastKind::Battle: return "the battle of " + field;
    case PastKind::Siege: return "the siege of " + at;
    case PastKind::Gate: return "the night the gate was opened";
    case PastKind::Freed: return "the freeing of the Lizardfolk";
    case PastKind::Razed: return "the burning of " + at;
    case PastKind::Peace: return std::string("the peace with ") + kFoe[e.shade % 5];
    case PastKind::Plague: return kSick[e.shade % 3];
    case PastKind::Famine: return "the hungry year";
    case PastKind::Flood: return "the flood at " + at;
    case PastKind::GreatFire: return "the great fire of " + at;
    case PastKind::MineFall: return "the mine collapse at " + at;
    case PastKind::Beast: return std::string("the ") + kBeast[e.shade % 3];
    case PastKind::Slain: return std::string("the killing of the ") + kBeast[e.shade % 3];
    case PastKind::Abandoned: return "the emptying of " + at;
    case PastKind::FeudBegan: return std::string("the quarrel over ") + kOver[e.shade % 7];
    case PastKind::Murder: return "the killing of " + nameOf(e.foe);
    case PastKind::Duel: return "the duel between " + nameOf(e.who) + " and " + nameOf(e.foe);
    case PastKind::Burning: return "the burning of the " + rs + " barn";
    case PastKind::MadePeace: return "the wedding of " + nameOf(e.who) + " and " + nameOf(e.foe);
    case PastKind::Eloped: return nameOf(e.who) + " running off with " + nameOf(e.foe);
    case PastKind::Revolt: return "the rising in " + at;
    case PastKind::Built: return "the building of " + std::string(kWorks[e.number % 6]) + " in " + at;
    case PastKind::RoadMade: return "the laying of " + (e.number < static_cast<int>(roads.size()) ? roads[static_cast<size_t>(e.number)] : std::string("the road"));
    case PastKind::Saint: return nameOf(e.who) + " nursing the sick";
    case PastKind::Song: return "the song of " + nameOf(e.who);
    default: return e.text;
  }
}

// The same event from the chronicle, from either family, or from someone who heard it from someone.
std::string History::tell(const Past& e, const Teller* t) const {
  if (e.kind == PastKind::Recent || e.kind == PastKind::Count) return e.text;
  const std::string at = e.place >= 0 ? places[static_cast<size_t>(e.place)].name : region, field = e.mark >= 0 ? marks[static_cast<size_t>(e.mark)].name : at;
  const std::string hs = e.house >= 0 ? houses[static_cast<size_t>(e.house)].name : "nobody", rs = e.rival >= 0 ? houses[static_cast<size_t>(e.rival)].name : "nobody", foe = kFoe[(e.kind == PastKind::Battle ? e.shade / 2 : e.shade) % 5];
  const std::string hp = plural(hs), rp = plural(rs);
  const bool ours = t && t->house >= 0 && t->house == e.house, theirs = t && t->house >= 0 && t->house == e.rival, home = t && t->place == e.place;
  uint64_t w = t ? mix64(t->wobble * 31u + static_cast<uint64_t>(e.id)) : 0; const int ago = to - e.year; const bool hazy = t && !ours && !theirs && (w % 100) < static_cast<uint64_t>(std::min(55, ago / 4 + (t->child ? 30 : 0)));
  auto nm = [&](int32_t f) -> std::string {
    if (f < 0) return "somebody";
    if (!t) return nameOf(f);
    for (size_t k = 0; k < t->line.size(); ++k) if (t->line[k] == f) { const bool g = figures[static_cast<size_t>(f)].female; const std::string r = g ? "mother " : "father "; return "my " + (k == 0 ? r : k == 1 ? "grand" + r : k == 2 ? "great-grand" + r : std::string("ancestor ")) + figures[static_cast<size_t>(f)].given; }
    if (hazy && (w >> 9) % 4 == 0) return e.house >= 0 && f == e.who ? "one of the " + hp : "somebody";
    return nameOf(f, !(t->house >= 0 && figures[static_cast<size_t>(f)].house == t->house));
  };
  // Numbers grow in the telling.
  auto many = [&](int n) { if (!t) return num(n); if (!hazy) return n > 12 ? "about " + std::to_string((n + 5) / 10 * 10) : num(n); const int big = n * (2 + static_cast<int>((w >> 20) % 4)); return big > 200 ? std::string("hundreds") : "near " + std::to_string((big + 5) / 10 * 10); };
  auto folk = [&](int n) { return t && !hazy && n > 12 ? many(n) + " people" : !t ? people(n) : many(n) + " people"; };
  const std::string who = nm(e.who), foeName = nm(e.foe); std::string s;
  switch (e.kind) {
    case PastKind::Founded: {
      const int live = static_cast<int>(places[static_cast<size_t>(e.place)].living); static const char* const why[6][3] = {{"where the roads would have to meet", "because everyone passed that way already", "where the river could be crossed"}, {"because the soil was black and deep", "after a dream about wheat", "on ground nobody else wanted, and was right about it"}, {"where the fish ran thick", "after the boat broke and there was no going home", "where the water stays open all winter"}, {"after finding ore in a stream bed", "on the word of a prospector who was drunk, and right", "because the hills rang hollow"}, {"where the trees were older than anyone's gods", "to cut timber for one winter, and stayed", "in a clearing nobody remembers making"}, {"for the grass", "because the sheep would not go any further", "where the wind keeps the flies off"}};
      s = who + " founded " + at + ", " + why[live][e.shade % 3]; if (e.place == 0) s = who + " swore " + at + " to " + lore::kEra + ", and was given " + region + " to keep"; break; }
    case PastKind::HouseCame: { static const char* const how[] = {"over the mountains with one cart", "by boat, in winter", "with nothing but a debt behind them", "following work", "with a letter of welcome nobody could find afterwards"}; s = (ours ? "my family came to " : "the " + hp + " came to ") + at + " " + how[e.shade % 5]; break; }
    case PastKind::Crowned: { const std::string title = e.who >= 0 && figures[static_cast<size_t>(e.who)].female ? "Lady" : "Lord"; s = who + " became " + title + " of " + region; if (e.number == 1) s += ", because the " + rp + " had no heir left"; else if (e.foe >= 0) s += " after " + nm(e.foe); if (theirs && e.number == 1) s += ". There was an heir. They just didn't ask us"; break; }
    case PastKind::Usurped: s = ours ? who + " took the High Hall, because somebody had to" : theirs ? who + " stole the High Hall from us, and every " + hs + " since has pretended otherwise" : who + " took the High Hall by force from " + foeName; break;
    case PastKind::Council: s = theirs ? at + " turned our family out and called it freedom" : (e.foe >= 0 ? "after " + foeName + ", " : std::string()) + at + " would have no more lords, and has chosen a mayor ever since"; break;
    case PastKind::War: s = "war came with " + foe; break;
    case PastKind::Battle: s = e.shade % 2 == 0 ? who + " broke " + foe + " at " + field + ". It cost " + folk(e.number) : who + " lost the battle of " + field + " to " + foe + ", and " + folk(e.number) + " with it"; if (ours && e.shade % 2) s = who + " held at " + field + " long after the rest had run. " + cap(folk(e.number)) + " died, and " + who + " got the blame"; else if (home && t && e.shade % 2 == 0 && !ours) s += ". Half of them were ours"; break;
    case PastKind::Siege: s = foe + " sat outside " + at + " for " + many(e.number) + " weeks and never got over the walls"; if (e.who >= 0) s += ". " + who + " held the gate"; if (hazy) s += ". They were eating rats by the end"; break;
    case PastKind::Gate:
      s = !t ? "a gate of " + at + " was opened from the inside, and " + foe + " were in the streets until morning. The walls held. People have looked at the " + hp + " ever since" : t->child ? "if you call somebody a gate-opener you have to go to bed. It's about the " + hp + ", but I'm not meant to say"
        : ours ? "somebody opened the gate to " + foe + ", and everybody looked at us. Nobody ever proved a thing, and I'll thank you not to bring it up" : "a " + hs + " opened the gate to " + foe + " from the inside. For money. Our walls never fell, we're proud of that. But you'll notice the " + hp + " are still rich"; break;
    case PastKind::Freed:
      s = !t ? std::string("Itzel Chainbreaker freed the Lizardfolk of Genas, and every land in ") + lore::kEra + " had to put its name to it" : t->child ? "a lady called Itzel broke all the chains. My grandfather goes quiet when you ask about before"
        : t->born <= e.year - 8 ? "the Lizardfolk were freed. I remember the bells. I remember who didn't come out to hear them, too, and some of them still sit at the front of the temple" : w % 2 ? "the Lizardfolk were freed. People here will tell you it was nothing to do with us. Ask them what they said about it before" : "the Lizardfolk were freed. Not before time, and there are houses in " + places[0].name + " where you still can't say so"; break;
    case PastKind::Razed: s = foe + " burned " + at + " to the ground, and " + folk(e.number) + " died"; break;
    case PastKind::Peace: s = e.number ? foe + " asked for peace, and got it" : "peace was bought from " + foe + ", and it was not cheap"; break;
    case PastKind::Plague: s = std::string(kSick[e.shade % 3]) + " killed " + folk(e.number) + ". " + at + " had it worst"; if (home && t) s += ". You can still see the long row in the graveyard"; break;
    case PastKind::Famine: s = "the harvests failed, and " + folk(e.number) + " starved"; if (t && t->child) s += ". They ate their shoes"; break;
    case PastKind::Flood: s = e.shade % 3 == 0 ? "the river took half of " + at + " in one night, and " + folk(e.number) + " with it" : e.shade % 3 == 1 ? "the river came up through the floors of " + at + ". " + cap(folk(e.number)) + " drowned" : at + " flooded in the thaw, and " + folk(e.number) + " drowned"; break;
    case PastKind::GreatFire: s = many(e.number) + " houses burned in " + at + " before the rain came"; if (t && (w >> 30) % 3 == 0) s += ". A baker's oven, they say. They always say it's a baker"; break;
    case PastKind::MineFall: s = "the mine at " + at + " came down on " + folk(e.number); if (home && t) s += ". Some say you can hear them knocking"; break;
    case PastKind::Beast: s = "a " + std::string(kBeast[e.shade % 3]) + " made its lair at " + field + " and killed " + folk(e.number) + " around " + at; if (t && t->child) s = "there was a " + std::string(kBeast[e.shade % 3]) + " as big as the temple, and it ate EVERYONE"; break;
    case PastKind::Slain: s = who + " killed the " + std::string(kBeast[e.shade % 3]) + " at " + field + (t && t->child ? " with ONE hit" : e.number == 1 ? ", and died of it" : ""); if (hazy && !(t && t->child)) s += ". Or it was a big dog. It depends who's had how much to drink"; break;
    case PastKind::Abandoned: s = e.cause >= 0 ? "the last families walked away from " + at : "the young left " + at + " one by one, until only the old were there, and then nobody was"; if (t) s += ". Nobody goes there now"; break;
    case PastKind::FeudBegan: s = ours || theirs ? "we fell out with the " + (ours ? rp : hp) + " over " + kOver[e.shade % 7] + ". They were in the wrong, and they knew it" : "the " + hp + " and the " + rp + " fell out over " + kOver[e.shade % 7]; if (t && !ours && !theirs) s += ". Ask either of them and you'll get a different story"; break;
    case PastKind::Murder:
      if (e.number == 1) s = ours ? foeName + " was found dead in " + at + ", and the " + rp + " have blamed us ever since. We had nothing to do with it" : theirs ? who + " murdered " + foeName + ". Nobody was ever charged, but everybody knew" : foeName + " was found dead in " + at + ". Nobody was charged, though the " + rp + " blamed the " + hp;
      else s = ours ? foeName + " came at " + who + " with a knife, and " + figures[static_cast<size_t>(e.who)].given + " was faster. The " + rp + " call it murder" : theirs ? who + " cut down " + foeName + " from behind, and no " + hs + " has ever said sorry for it" : who + " killed " + foeName + " in " + at;
      break;
    case PastKind::Duel: s = theirs ? who + " killed " + foeName + " in a duel. The sun was in " + figures[static_cast<size_t>(e.foe)].given + "'s eyes" : who + " killed " + foeName + " in a fair duel" + (ours ? ", whatever you hear" : " at " + at); break;
    case PastKind::Burning: s = ours ? "the " + rp + "' barn burned down. It was lightning" : theirs ? "the " + hp + " burned our barn with the animals inside" : "the " + rp + "' barn burned in the night, and people looked at the " + hp; break;
    case PastKind::MadePeace: s = who + " married " + foeName + ", and the " + hp + " and the " + rp + " put down their quarrel"; break;
    case PastKind::Eloped: s = who + " ran off with " + foeName + ", with both families shouting after them"; if (theirs || ours) s += ". We don't talk about it"; break;
    case PastKind::Revolt: s = who + " led " + at + " in a rising against " + foeName + ", and " + folk(e.number) + " died"; if (theirs) s = "a mob in " + at + " rose against " + foeName + " and called it justice"; break;
    case PastKind::Built: s = who + (e.who < 0 ? " built " : " built ") + kWorks[e.number % 6] + (e.number == 3 ? "" : " in " + at); break;
    case PastKind::RoadMade: { const std::string rn = e.number < static_cast<int>(roads.size()) ? roads[static_cast<size_t>(e.number)] : "the road"; s = e.who >= 0 ? who + " had " + rn + " laid to " + at : rn + " was laid to " + at; break; }
    case PastKind::Saint: s = who + " nursed the sick of " + at + " when nobody else would go in"; break;
    case PastKind::Song: s = who + " wrote the song people still sing about " + (e.cause >= 0 ? whyIt(events[static_cast<size_t>(e.cause)]) : "home"); break;
    default: s = e.text; break;
  }
  return cap(s);
}

std::vector<int32_t> History::stories(const Teller& t, int max) const {
  std::vector<std::pair<float, int32_t>> l;
  for (const Past& e : events) {
    float s = static_cast<float>(e.weight) * 1.1f + static_cast<float>(mix64(t.wobble + static_cast<uint64_t>(e.id) * 7919u) >> 40) / 16777216.0f * 4;
    if (e.place == t.place) s += 1.6f;
    if (t.house >= 0 && (e.house == t.house || e.rival == t.house)) s += e.kind == PastKind::HouseCame ? 1.0f : 2.6f;
    for (int32_t f : t.line) if (f == e.who || f == e.foe) s += 3;
    if (t.born > 0 && e.year > t.born + 5) s += 2;
    if (e.kind == PastKind::RoadMade || (e.kind == PastKind::Built && e.place != t.place) || (e.kind == PastKind::HouseCame && e.house != t.house)) s -= 4;
    if (t.child) s += e.kind == PastKind::Slain || e.kind == PastKind::Beast ? 6.0f : e.kind == PastKind::Siege || e.kind == PastKind::Battle ? 2.0f : -2.0f;
    l.push_back({s, e.id});
  }
  std::sort(l.begin(), l.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
  std::vector<int32_t> out; for (size_t i = 0; i < l.size() && static_cast<int>(i) < max; ++i) out.push_back(l[i].second);
  return out;
}

// ---------------------------------------------------------------- people of today
std::vector<int32_t> Town::ancestors(const Person& p) const {  // figures only, nearest first, following whichever parent is on record
  std::vector<int32_t> out; if (!past_) return out; const Person* q = &p; int depth = 0;
  while (q->forebear < 0 && depth < 6) { const Id up = q->father >= 0 && P(q->father).born == q->born ? q->father : q->mother >= 0 ? q->mother : q->father; if (up < 0) break; q = &P(up); out.push_back(-1); ++depth; }
  for (int32_t f = q->forebear; f >= 0 && out.size() < 16;) { out.push_back(f); const Figure& g = past_->figures[static_cast<size_t>(f)]; const int32_t a = g.father, b = g.mother; f = a >= 0 && past_->figures[static_cast<size_t>(a)].house == g.house ? a : b >= 0 && past_->figures[static_cast<size_t>(b)].house == g.house ? b : a >= 0 ? a : b; }
  return out;
}

Teller Town::teller(const Person& p) const {
  Teller t; t.house = familyIndex(p.born); if (t.house < 0) t.house = p.house; t.place = p.visitor && p.livesIn >= 0 ? p.livesIn : index_; t.born = p.birthDay / kDaysPerYear; t.child = ageOn(p, today()) < 14; t.wobble = mix64(static_cast<uint64_t>(p.soul) + 77u); t.line = ancestors(p);
  return t;
}

int Town::storiesKnown(const Person& p) const {
  if (!past_ || p.player) return 0;
  const int a = ageOn(p, today()); if (a < 5) return 0;
  return clampi(static_cast<int>(1.5f + p.trait[Openness] * 2 + static_cast<float>(a) / 14.0f), 1, 9);
}

std::string Town::oldStory(const Person& p, int n) const {
  if (!past_) return "Old stories? I only know this town, and it's as old as it looks.";
  const Teller t = teller(p); const int known = storiesKnown(p); const std::vector<int32_t> l = past_->stories(t, known);
  if (l.empty()) return "I'm too little to know any.";
  if (n >= known) return p.trait[Sociability] < -0.25f ? "That's all of it." : "That's every old story I've got. Ask somebody older.";
  // Some also keep a tale from before anyone wrote things down.
  const uint64_t old = mix64(t.wobble ^ 0x54414c45u); const bool keeps = known > 2 && old % 3 != 0;
  if (keeps && n == 1) { const lore::Tale& q = lore::kTale[(old >> 8) % static_cast<uint64_t>(lore::kTales)]; return (t.child ? "This is true. " : (old >> 20) % 2 ? "This one's older than the stones. " : "Everybody knows this one, or some of it. ") + cap(t.child ? q.child : q.told) + "."; }
  const Past& e = past_->events[static_cast<size_t>(l[static_cast<size_t>(std::max(0, keeps && n > 1 ? n - 1 : n))])]; const int ago = dateOf(now_).year - e.year; const uint64_t w = mix64(t.wobble + static_cast<uint64_t>(e.id));
  std::string lead;
  if (e.year > t.born + 5) lead = ago < 2 ? "This was only lately. " : "I was " + std::string(e.year - t.born < 14 ? "a child" : e.kind == PastKind::Freed || (e.place >= 0 && e.place != t.place) ? "young" : e.year - t.born < 25 ? "young" : w % 2 ? "about" : "there") + ((e.kind == PastKind::Freed || (e.place >= 0 && e.place != t.place)) ? " when word of this came. " : " for this one. ");
  else if (t.child) lead = w % 2 ? "My teacher told us this. " : "This is true. ";
  else if (ago > 90) lead = w % 3 == 0 ? "In the year " + std::to_string(e.year) + ", if you believe the stones: " : w % 3 == 1 ? "This is going back a long way. " : "My grandmother's grandmother used to tell this. ";
  else lead = w % 3 == 0 ? "Some " + std::to_string((ago + 5) / 10 * 10) + " years back: " : w % 3 == 1 ? "My parents remembered this. " : "";
  std::string s = lead + past_->tell(e, &t) + ".";
  if (e.cause >= 0 && !t.child && w % 5 < 3) s += " It all came out of " + past_->whyIt(past_->events[static_cast<size_t>(e.cause)]) + ", if you ask me.";
  return s;
}

const Past* Town::grudgeStory(const Person& a, const Person& b) const { if (!past_ || a.house < 0 || b.house < 0 || past_->grudge(a.house, b.house) < 25) return nullptr; const int32_t e = past_->lastBetween(a.house, b.house); return e < 0 ? nullptr : &past_->events[static_cast<size_t>(e)]; }

void Region::tracePeople() {
  Rng r(rng_.next());
  for (int i = 0; i < size(); ++i) {
    Town& t = at(i);
    for (size_t k = 0; k < t.people_.size(); ++k) {
      Person& p = t.people_[k]; if (p.player || p.mother >= 0 || p.father >= 0 || p.forebear >= 0 || p.soul >> 20 != i) continue;
      const int house = familyIndex(p.born); if (house < 0) continue; const int born = p.birthDay / kDaysPerYear;
      if (p.household >= 0) for (Id m : t.houseOf(p).members) { const Person& q = t.P(m); if (q.id != p.id && q.forebear >= 0 && q.born == p.born && p.partner != q.id && std::abs(q.birthDay - p.birthDay) < 15 * kDaysPerYear) { const int gap = born - history_->figures[static_cast<size_t>(q.forebear)].born; const Figure& f = history_->figures[static_cast<size_t>(q.forebear)]; if (gap > 18 && gap < 46 && !(p.partner >= 0 && history_->siblings(t.P(p.partner).forebear, q.forebear)) && (f.died == 0 || f.died >= born)) p.forebear = q.forebear; } }
      const int32_t spouse = p.partner >= 0 ? t.P(p.partner).forebear : -1;
      if (p.forebear < 0) p.forebear = history_->parentFor(r, house, i, born, spouse);
    }
  }
  // Everyone's copies agree, brothers and sisters know each other, and those who live apart visit.
  struct Sib { int32_t fore, soul; int town; Id id; }; std::vector<Sib> all;
  for (int i = 0; i < size(); ++i) for (Person& p : at(i).people_) {
    if (p.soul >> 20 != i && p.soul != kPlayerSoul) { const Town& h = town(p.soul >> 20); p.forebear = h.people_[static_cast<size_t>(p.soul & 0xfffff)].forebear; continue; }
    if (p.forebear >= 0 && p.alive && !p.player) all.push_back({p.forebear, p.soul, i, p.id});
  }
  std::sort(all.begin(), all.end(), [](const Sib& a, const Sib& b) { return a.fore != b.fore ? a.fore < b.fore : a.soul < b.soul; });
  for (size_t a = 0; a < all.size(); ++a) for (size_t b = a + 1; b < all.size() && all[b].fore == all[a].fore; ++b) {
    if (all[a].town != all[b].town) { if (at(all[a].town).age(at(all[a].town).P(all[a].id)) >= 18 && at(all[b].town).age(at(all[b].town).P(all[b].id)) >= 18) { ties_.push_back({all[a].soul, all[b].soul}); mirror(all[a].town, all[a].id, all[b].town, 1); mirror(all[b].town, all[b].id, all[a].town, 1); } continue; }
    Town& t = at(all[a].town); if (t.P(all[a].id).household == t.P(all[b].id).household) continue;
    for (int k = 0; k < 2; ++k) { Rel& q = t.rel(k ? all[b].id : all[a].id, k ? all[a].id : all[b].id); const float warm = r.range(8, 62); q.affection = std::max(q.affection, warm); q.trust = std::max(q.trust, warm * 0.8f); q.familiarity = std::max(q.familiarity, 85.0f); }
  }
}

// What this place does with its past: the square, the school and the statue.
void Region::commemorate() {
  for (int i = 0; i < size(); ++i) { Town& t = at(i); t.places_[0].name = history_->places[static_cast<size_t>(i)].square; for (Business& b : t.businesses_) if (b.kind == BizKind::School) { const int32_t f = history_->places[static_cast<size_t>(i)].hero; for (const Past& e : history_->events) if (e.kind == PastKind::Built && e.number == 2 && e.place == i && e.who >= 0) { b.name = history_->nameOf(e.who, false).substr(0, history_->figures[static_cast<size_t>(e.who)].given.size()) + " " + history_->houses[static_cast<size_t>(history_->figures[static_cast<size_t>(e.who)].house)].name + " School"; t.L(b.place).name = b.name; } (void)f; } }
}

// Once a day: today's news worth keeping goes into the chronicle, and family quarrels move with it.
void Region::keepChronicle() {
  if (history_->houses.empty()) return;
  const int year = dateOf(now_).year;
  if (now_ / kDay % kDaysPerYear == 0) for (float& g : history_->grudges) g = std::max(0.0f, g * 0.92f - 0.3f);
  chronicled_.resize(towns_.size(), 0);
  for (int i = 0; i < size(); ++i) {
    Town& t = at(i); const std::vector<Event>& ev = t.events_; size_t k = ev.size(); while (k > 0 && ev[k - 1].id > chronicled_[static_cast<size_t>(i)]) --k;
    for (; k < ev.size(); ++k) {
      const Event& e = ev[k]; chronicled_[static_cast<size_t>(i)] = e.id; if (e.origin >= 0) continue; std::string text;
      if (e.kind == Ev::Founded || e.kind == Ev::Grew || e.kind == Ev::Elected || e.kind == Ev::Banished || e.kind == Ev::HarvestFailed || e.kind == Ev::Fever || (e.kind == Ev::Slain && e.weight >= 3) || (e.kind == Ev::Delved && static_cast<int>(e.amount) % 8 == 2) || (e.kind == Ev::Death && e.a >= 0 && e.a == t.mayor_)) text = t.describe(e);
      const int x = e.a >= 0 ? t.P(e.a).house : -1, y = e.b >= 0 ? t.P(e.b).house : -1;
      if (x >= 0 && y >= 0 && x != y) {
        const float was = history_->grudge(x, y); const std::string a = history_->houses[static_cast<size_t>(x)].name, b = history_->houses[static_cast<size_t>(y)].name;
        const float more = e.kind == Ev::Fight ? 2.5f : e.kind == Ev::Theft && e.closed ? 1.5f : e.kind == Ev::Threat || e.kind == Ev::Insult ? 0.6f : 0.0f;
        if (more > 0) { history_->setGrudge(x, y, was + more); if (was <= 35 && was + more > 35) text = "The " + plural(a) + " and the " + plural(b) + " began a feud. It came to a head when " + lowerFirst(t.describe(e)) + " in " + t.name(); }
      }
      if (e.kind == Ev::Wedding && e.a >= 0 && e.b >= 0) { const int p = familyIndex(t.P(e.a).born), q = familyIndex(t.P(e.b).born); const float was = history_->grudge(p, q); if (was > 0) history_->setGrudge(p, q, was * 0.35f); if (was > 35) text = t.describe(e) + ", and the " + plural(history_->houses[static_cast<size_t>(p)].name) + " and the " + plural(history_->houses[static_cast<size_t>(q)].name) + " ended their feud"; }
      if (e.kind == Ev::Elected && e.a >= 0) for (size_t q = history_->events.size(); q-- > 0;) {  // re-elected is not news
        const Past& o = history_->events[q]; if (o.kind != PastKind::Recent) break;
        if (o.town == i && o.number == 1) { if (o.soul == t.P(e.a).soul) text.clear(); break; }
      }
      if (text.empty()) continue;
      Past p; p.number = e.kind == Ev::Elected ? 1 : 0; p.id = static_cast<int32_t>(history_->events.size()); p.kind = PastKind::Recent; p.year = static_cast<int16_t>(year); p.place = p.town = static_cast<int16_t>(i); p.weight = e.kind == Ev::Elected && t.kind() == SiteKind::Village ? 1 : 2; p.house = static_cast<int16_t>(x); p.rival = static_cast<int16_t>(y); p.soul = e.a >= 0 ? t.P(e.a).soul : -1; p.text = text;
      if (x >= 0 && y >= 0) p.cause = history_->lastBetween(x, y);
      if (e.kind == Ev::Elected) p.house = p.rival = -1;
      history_->events.push_back(p);
    }
  }
}

bool Region::historySound() const {
  const History& h = *history_; const int f = static_cast<int>(h.figures.size()), e = static_cast<int>(h.events.size()), q = static_cast<int>(h.houses.size()), p = static_cast<int>(h.places.size()), m = static_cast<int>(h.marks.size());
  auto in = [](int v, int n) { return v >= -1 && v < n; };
  if (q < kHouses || p < size() || h.grudges.size() != static_cast<size_t>(q) * static_cast<size_t>(q)) return false;
  for (const Figure& x : h.figures) if (x.house < 0 || x.house >= q || x.home < 0 || x.home >= p || !in(x.mother, f) || !in(x.father, f) || !in(x.spouse, f) || x.epithet > 7) return false;
  for (const Past& x : h.events) if (x.kind >= PastKind::Count || !in(x.place, p) || !in(x.who, f) || !in(x.foe, f) || !in(x.house, q) || !in(x.rival, q) || !in(x.mark, m) || x.cause >= x.id || x.cause < -1 || x.number < 0 || (x.place < 0 && x.kind == PastKind::Founded)) return false;
  for (const Past& x : h.events) if ((x.kind == PastKind::Murder || x.kind == PastKind::Duel || x.kind == PastKind::Burning || x.kind == PastKind::Eloped || x.kind == PastKind::MadePeace) && (x.who < 0 || x.foe < 0 || x.house < 0 || x.rival < 0)) return false;
  for (const OldPlace& x : h.places) if (static_cast<int>(x.living) > 5 || !in(x.hero, f)) return false;
  for (const House& x : h.houses) if (x.name.empty() || !in(x.founder, f)) return false;
  for (const Mark& x : h.marks) if (!in(x.event, e)) return false;
  for (const auto& t : towns_) for (const Person& x : t->people()) if (!in(x.house, q) || !in(x.forebear, f)) return false;
  return true;
}

}  // namespace hz
