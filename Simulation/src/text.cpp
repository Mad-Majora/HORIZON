// Words. Every sentence here is assembled from what the simulation knows about
// the person speaking: their memories, opinions, mood and manner.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

const char* placeKindName(PlaceKind k) {
  static const char* n[] = {"Farm","Pasture","Mill","Bakery","Butchery","Fishery","Tavern","Woodyard","Smithy","Mine","Weaving House","Tailor's Shop","Carpentry","Apothecary","General Store","Builders' Yard","Temple","Watch House","Town Hall","School","House","Square","Field","Meadow","Graveyard","Riverbank","Woods","Gate"};
  return n[static_cast<int>(k)];
}
const char* roomKindName(RoomKind k) {
  static const char* n[] = {"Main room","Kitchen","Bedroom","Landing","Shop floor","Workshop","Storeroom","Office","Taproom","Guest room","Nave","Vestry","Cell","Classroom","Cellar","Guard room","Sickroom","Council hall"};
  return n[static_cast<int>(k)];
}
const char* seasonName(Season s) { static const char* n[] = {"Spring","Summer","Autumn","Winter"}; return n[static_cast<int>(s)]; }
const char* weekdayName(int d) { static const char* n[] = {"Firstday","Millday","Marketday","Forgeday","Riverday","Hearthday","Restday"}; return n[clampi(d, 0, 6)]; }
const char* hobbyName(Hobby h) { static const char* n[] = {"fishing","reading","gardening","playing the fiddle","wood carving","stargazing","dice","sketching","foraging","singing"}; return n[static_cast<int>(h)]; }
std::string clockText(int m) { std::string h = std::to_string(m / 60), s = std::to_string(m % 60); return (h.size() < 2 ? "0" : "") + h + ":" + (s.size() < 2 ? "0" : "") + s; }

namespace {
std::string lower(std::string s) { if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] + 32); return s; }
std::string upperFirst(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coins(float c) { int n = std::max(1, static_cast<int>(c + 0.5f)); return n == 1 ? "a coin" : std::to_string(n) + " coins"; }
std::string an(const std::string& s) { return (std::string("aeiouAEIOU").find(s[0]) != std::string::npos ? "an " : "a ") + s; }
struct Say {  // picks stable but varied lines without touching the simulation's randomness
  uint64_t h;
  std::string pick(std::initializer_list<const char*> l) { h = mix64(h); return *(l.begin() + static_cast<std::ptrdiff_t>(h % l.size())); }
  float unit() { h = mix64(h); return static_cast<float>(h >> 40) / 16777216.0f; }
};
}  // namespace

std::string Town::fullName(Id p) const { return p < 0 ? "someone" : P(p).given + (P(p).folk == Folk::DarkElf ? "-" : " ") + P(p).family; }

std::string Town::birthName(Id p) const { return p < 0 ? "someone" : P(p).given + " " + P(p).born; }

std::string Town::jobTitle(const Person& p) const {
  int a = ageOn(p, today());
  if (p.player) return p.business >= 0 ? (B(p.business).owner == p.id ? "owner of " : "working at ") + B(p.business).name : p.household >= 0 && houseOf(p).home >= 0 ? "of " + name_ : "traveller";
  if (a < 6) return "small child";
  if (a < 14) return "schoolchild";
  if (p.livesIn != index_) return p.visitor ? (p.errand == Errand::Trade ? "carter from " : "visitor from ") + siteName(p.livesIn) : "of " + siteName(p.livesIn);
  if (p.business < 0) return a >= 64 ? "retired" : p.children.empty() ? "out of work" : "keeps house";
  const Business& b = B(p.business); bool boss = b.owner == p.id;
  static const char* own[] = {"farmer","herder","miller","baker","butcher","master fisher","innkeeper","head woodcutter","blacksmith","mine captain","master weaver","tailor","master carpenter","apothecary","shopkeeper","master builder","high priest","captain of the watch","mayor","schoolmaster"};
  static const char* hand[] = {"farmhand","shepherd","mill hand","baker's hand","butcher's hand","fisher","tavern server","woodcutter","smith's striker","miner","weaver","seamster","joiner","herbalist","shop clerk","builder","priest","watch guard","town clerk","teacher"};
  if (b.kind == BizKind::Hall && boss && mayor_ != p.id) return "town steward";
  if (b.kind == BizKind::Hall && manaWarden() == p.id) return "Mana-warden";
  std::string t = boss ? own[static_cast<int>(b.kind)] : hand[static_cast<int>(b.kind)];
  if (a < 18) return "apprentice " + t;
  return t;
}

std::string Town::activityLine(const Activity& a, const Person& p) const {
  Say s{mix64(static_cast<uint64_t>(p.id) * 31u + static_cast<uint64_t>(p.departT))};
  const Place* pl = a.place >= 0 ? &L(a.place) : nullptr;
  bool home = pl && p.household >= 0 && houseOf(p).home == pl->id;
  std::string at = !pl ? "" : home ? "at home" : pl->kind == PlaceKind::House ? (pl->household >= 0 && !households_[static_cast<size_t>(pl->household)].members.empty() ? "at the " + P(households_[static_cast<size_t>(pl->household)].members[0]).family + " house" : "at a neighbour's house")
    : pl->kind == PlaceKind::Square ? (kind_ == SiteKind::Village ? "on the green" : "in " + pl->name) : pl->kind == PlaceKind::Woods ? "in " + pl->name : pl->kind == PlaceKind::Field || pl->kind == PlaceKind::Meadow ? "in " + pl->name : "at " + (pl->name.rfind("The ", 0) == 0 ? lower(pl->name) : pl->name.find("'s ") != std::string::npos || pl->name.rfind("the ", 0) == 0 || pl->kind == PlaceKind::Graveyard ? pl->name : "the " + pl->name);
  std::string with = a.who >= 0 ? P(a.who).given : "";
  switch (a.kind) {
    case Act::Sleep: return "Asleep " + at;
    case Act::Eat: return (a.why == Why::FamilySupper ? "Having supper with the family" : "Eating") + (" " + at);
    case Act::School: return "In lessons at the schoolhouse";
    case Act::Shop: return std::string("Buying ") + goodInfo(a.good).name + " " + at;
    case Act::Drink: return "Drinking " + at;
    case Act::Visit: return "Visiting " + with + " " + at;
    case Act::Stroll: return "Out walking, " + at;
    case Act::Chat: return "Talking with people " + at;
    case Act::Worship: return std::string("Praying to ") + lore::godName(shownGod(p)) + " at the temple";
    case Act::Play: return "Playing " + at;
    case Act::Hobby: { static const char* n[] = {"Fishing","Reading","Tending a garden","Playing the fiddle","Carving wood","Watching the sky","Playing dice","Sketching","Foraging","Singing"}; return std::string(n[static_cast<int>(p.hobby)]) + " " + at; }
    case Act::Chores: return s.pick({"Doing the housework", "Mending and cleaning", "Seeing to the house"}) + " " + at;
    case Act::Childcare: return "Minding the little ones";
    case Act::RestSick: return "Resting in bed " + at;
    case Act::SeeHealer: return a.who >= 0 ? "Being mended by " + with : std::string("Being treated at the apothecary");
    case Act::Court: return "Spending time with " + with + " " + at;
    case Act::Mourn: return a.who >= 0 ? "At " + with + "'s grave" : "At the graveyard";
    case Act::Attend: return a.why == Why::Meeting ? "At a meeting " + at : a.why == Why::Trial ? (a.who == p.id ? std::string("On trial") : "At the trial of " + with) : a.why == Why::Wedding ? "At a wedding" : a.why == Why::Funeral ? "At " + with + "'s funeral" : a.why == Why::Naming ? "Visiting " + with + ", who is new" : "At the festival " + at;
    case Act::SeekWork: return "Asking for work " + at;
    case Act::Jail: return "Locked in a cell at the Watch House";
    case Act::Build: return std::string(p.id % 3 == 0 ? "Cutting timber for the new " : p.id % 3 == 1 ? "Raising the frame of the new " : "Digging footings for the new ") + lower(placeKindName(L(a.place).kind));
    case Act::FightFire: return "Fighting the fire " + at;
    case Act::Steal: return "Somewhere they should not be, " + at;
    case Act::Work: {
      if (p.visitor) return s.pick({"Unloading the cart", "Haggling over a load", "Checking the harness", "Talking prices"}) + " " + at;
      if (p.business < 0) return "Working " + at;
      switch (B(p.business).kind) {
        case BizKind::Farm: { Season sn = dateOf(now_).season; return sn == Season::Spring ? s.pick({"Sowing", "Hoeing the rows", "Clearing stones"}) + " " + at : sn == Season::Summer ? s.pick({"Weeding", "Watering the rows", "Cutting hay"}) + " " + at : sn == Season::Autumn ? s.pick({"Bringing in the harvest", "Threshing", "Digging roots"}) + " " + at : s.pick({"Mending fences", "Spreading manure", "Repairing tools"}) + " " + at; }
        case BizKind::Pasture: return s.pick({"Watching the flock", "Shearing", "Moving the herd"}) + " " + at;
        case BizKind::Mill: return s.pick({"Grinding grain", "Dressing the millstone", "Sacking flour"}) + " " + at;
        case BizKind::Bakery: return s.pick({"Kneading dough", "Working the ovens", "Shaping loaves", "Selling bread"}) + " " + at;
        case BizKind::Butcher: return s.pick({"Cutting meat", "Salting a side of pork", "Serving at the counter"}) + " " + at;
        case BizKind::Fishery: return s.pick({"Hauling nets", "Setting lines", "Mending nets"}) + " " + at;
        case BizKind::Tavern: return s.pick({"Pouring ale", "Carrying plates", "Tapping a new barrel", "Wiping down tables"}) + " " + at;
        case BizKind::Woodcutter: return s.pick({"Felling a tree", "Splitting logs", "Stacking timber"}) + " " + at;
        case BizKind::Smithy: return s.pick({"Hammering at the anvil", "Working the bellows", "Sharpening tools"}) + " " + at;
        case BizKind::Mine: return s.pick({"Cutting ore", "Hauling carts", "Shoring up a tunnel"}) + " " + at;
        case BizKind::Weaver: return s.pick({"Weaving at the loom", "Carding wool", "Dyeing cloth"}) + " " + at;
        case BizKind::Tailor: return s.pick({"Cutting a pattern", "Stitching a coat", "Taking measurements"}) + " " + at;
        case BizKind::Carpenter: return s.pick({"Planing a tabletop", "Joining a chair", "Sawing boards"}) + " " + at;
        case BizKind::Apothecary: return s.pick({"Grinding herbs", "Brewing a tincture", "Seeing patients"}) + " " + at;
        case BizKind::Store: return s.pick({"Serving customers", "Counting stock", "Unpacking crates"}) + " " + at;
        case BizKind::Builder: return s.pick({"Cutting beams", "Mixing mortar", "Drawing up plans"}) + " " + at;
        case BizKind::Temple: return s.pick({"Tending the altar flame", "Hearing troubles", "Copying scripture"}) + " " + at;
        case BizKind::Watch: return pl && pl->kind == PlaceKind::Watch ? s.pick({"On duty at the Watch House", "Writing up the log at the Watch House"}) : "On patrol " + at;
        case BizKind::Hall: return s.pick({"Going through the ledgers", "Hearing petitions", "Writing letters"}) + " " + at;
        case BizKind::School: if (past_ && (now_ / 120 + p.id) % 3 == 0) { const std::vector<int32_t> l = past_->stories(teller(p), 6); if (!l.empty()) return "Teaching the children about " + past_->whyIt(past_->events[static_cast<size_t>(l[static_cast<size_t>(now_ / 360 % static_cast<int64_t>(l.size()))])]); }
          return s.pick({"Teaching letters", "Teaching sums", "Telling the children old histories"}) + " " + at;
        default: return "Working " + at;
      }
    }
    default: return p.player ? "Standing " + at : "Waiting " + at;
  }
}

std::string Town::activityText(const Person& p) const {
  if (!p.alive) return p.livesIn == index_ ? "Buried in " + placeCalled(PlaceKind::Graveyard) : "Dead";
  if (p.away) { const Exile* x = magic_ && p.act.why == Why::Exile ? magic_->exile(p.soul) : nullptr; return x ? "Driven out. Living alone at " + markName(x->mark) : std::string("Away on a journey"); }
  if (!p.inTown) return p.livesIn != index_ && p.livesIn >= 0 ? "Lives in " + siteName(p.livesIn) : "Left " + name_;
  std::string t = activityLine(p.act, p);
  if (p.arriveT > now_) return "Walking. Next: " + lower(t);
  return t;
}

std::string Town::reasonText(const Person& p) const {
  if (!p.alive || !p.inTown) return "";
  const Household& h = houseOf(p);
  auto who = [&]() { return p.act.who >= 0 ? P(p.act.who).given : std::string("someone"); };
  switch (p.act.why) {
    case Why::Night: { int b, u; bedtime(p, b, u); return "Usually sleeps from about " + clockText(b % kDay) + " to " + clockText(u) + "."; }
    case Why::Exhausted: return "Too tired to do anything else.";
    case Why::Hungry: return p.act.place >= 0 && L(p.act.place).kind == PlaceKind::Tavern ? "Hungry, and has the coin to eat out." : "Hungry.";
    case Why::FamilySupper: return "The household eats together in the evening.";
    case Why::Shift: return "Works " + clockText(p.shiftStart % kDay) + " to " + clockText(p.shiftEnd % kDay) + (p.mood < -30 ? ", though their heart is not in it." : ".");
    case Why::PantryLow: return "Food at home is running low.";
    case Why::NeedGoods: return std::string("The household needs ") + goodInfo(p.act.good).name + ".";
    case Why::Lonely: return "Wants company.";
    case Why::Friend: { const Rel* r = findRel(p.id, p.act.who); return "Fond of " + who() + (r && r->affection > 65 ? ", one of their closest friends." : "."); }
    case Why::Bored: return "Time to themselves.";
    case Why::Faith: return "It has been a while since they prayed.";
    case Why::Grief: return p.act.kind == Act::Mourn ? "Still grieving for " + who() + "." : "Grieving, and looking for comfort.";
    case Why::Romance: return std::string(p.bond == Bond::Betrothed ? "Soon to be married to " : "Courting ") + who() + ".";
    case Why::Baby: return "Nobody else is home to watch the children.";
    case Why::Ill: return p.illness > 0.7f ? "Gravely ill." : "Down with a sickness.";
    case Why::Injured: return "Recovering from an injury.";
    case Why::Wedding: return p.act.who == p.id || p.partner == p.act.who ? "It is their own wedding." : "Invited, as a friend or relative of the couple.";
    case Why::Funeral: return "Came to say goodbye to " + who() + ".";
    case Why::Trial: return p.act.who == p.id ? "There is nowhere else they are allowed to be." : "Somebody is on trial, and nobody wants to be told about it afterwards.";
    case Why::Naming: return "There is a new child, and everyone has to hold it.";
    case Why::Festival: return "Nobody wants to miss the festival.";
    case Why::Jobless: return "Out of work" + std::string(h.coin < 60 ? " and nearly out of money." : ".");
    case Why::Desperate: return "Down to " + coins(h.coin) + ", and desperate.";
    case Why::Greedy: return "Saw a chance and took it.";
    case Why::Sentence: return "Serving " + std::to_string(std::max(1, p.jailUntilDay - today())) + " more days.";
    case Why::Alarm: return "Heard the fire bell.";
    case Why::Restless: return "Felt like some air.";
    case Why::HouseWork: return "Things need doing at home.";
    case Why::Lessons: return "School runs until early afternoon.";
    case Why::Troubled: return "Has something weighing on them.";
    case Why::Market: return p.visitor ? "Came from " + siteName(p.livesIn) + " for Marketday." : "It is Marketday.";
    case Why::Hunt: return "Out hunting.";
    case Why::Delve: return "Gone to see what is left of the old places.";
    case Why::Soldiering: return "Gone for a soldier.";
    case Why::Raising: return "If they don't build it, nobody will.";
    case Why::Exile: return "Driven out of " + name_ + ".";
    case Why::Cart: return "Drove a cart here from " + siteName(p.livesIn) + ".";
    case Why::Meeting: return secretive(p) ? "Would rather not say." : "Everyone sworn to " + powers_->list[static_cast<size_t>(std::max<int>(0, p.faction))].name + " is expected.";
    case Why::Kin: return "Came from " + siteName(p.livesIn) + " to see family.";
    default: return "";
  }
}

std::string Town::personality(const Person& p) const {
  static const char* hi[] = {"curious","hard-working","outgoing","kind-hearted","anxious","honest to a fault","ambitious","fearless"};
  static const char* lo[] = {"set in their ways","easygoing about work","reserved","sharp-edged","hard to rattle","loose with the truth","content with little","timid"};
  std::vector<std::pair<float, int>> v; for (int i = 0; i < TraitCount; ++i) v.push_back({-std::fabs(p.trait[i]), i});
  std::sort(v.begin(), v.end());
  std::string out; int n = 0;
  for (auto& [m, i] : v) { if (-m < 0.25f && n >= 1) break; if (n == 3) break; if (n) out += ", "; out += p.trait[i] > 0 ? hi[i] : lo[i]; ++n; }
  return upperFirst(out);
}

std::string Town::moodText(const Person& p) const {
  if (p.illness > 0.35f) return "Ill";
  float m = p.mood;
  return m > 55 ? "Overjoyed" : m > 32 ? "Happy" : m > 12 ? "Content" : m > -8 ? "All right" : m > -28 ? "Low" : m > -50 ? "Unhappy" : "Miserable";
}

std::string Town::relationText(Id a, Id b) const {
  const Person &p = P(a), &q = P(b); const Rel* r = findRel(a, b);
  if (p.partner == b) return p.bond == Bond::Married ? (q.female ? "wife" : "husband") : p.bond == Bond::Betrothed ? "betrothed" : "sweetheart";
  if (p.mother == b) return "mother";
  if (p.father == b) return q.female ? "mother" : "father";
  if (q.mother == a || q.father == a) return q.female ? "daughter" : "son";
  if ((p.mother >= 0 && p.mother == q.mother) || (p.father >= 0 && p.father == q.father) || (p.forebear >= 0 && p.forebear == q.forebear)) return q.female ? "sister" : "brother";
  if (related(p, q)) return p.birthDay < q.birthDay - 20 * kDaysPerYear ? (q.female ? "niece or granddaughter" : "nephew or grandson") : q.birthDay < p.birthDay - 20 * kDaysPerYear ? "elder relative" : "cousin";
  if (!r) return "stranger";
  if (p.business >= 0 && p.business == q.business && std::fabs(r->affection) < 35) return B(p.business).owner == b ? "employer" : "workmate";
  if (r->affection > 62) return "close friend";
  if (r->affection > 32) return "friend";
  if (r->affection < -55) return "enemy";
  if (r->affection < -25) return "dislikes them";
  if (r->fear > 40) return "afraid of them";
  return r->familiarity > 25 ? "acquaintance" : "barely knows them";
}

// reader None: a chronicler. Otherwise the event as that person would tell it to the player.
std::string Town::describe(const Event& e, Id blamed, Id reader) const {
  if (!e.tale.empty() && (e.origin >= 0 || e.kind < Ev::Crafted || e.kind > Ev::Poisoned)) return e.tale;  // for these, the tale is only the name of the thing
  if (blamed == -2) blamed = e.a;
  auto nm = [&](Id i, bool subject) -> std::string {
    if (i < 0) return "someone";
    if (reader == None || (reader < 0 && i != player_)) return fullName(i);
    if (i == reader) return subject ? "I" : "me";
    if (i == player_) return "you";
    std::string r = relationText(reader, i);
    static const char* kin[] = {"mother","father","wife","husband","sister","brother","daughter","son","betrothed","sweetheart","cousin"};
    for (const char* k : kin) if (r == k) return "my " + r + " " + P(i).given;
    const Rel* rr = findRel(reader, i);
    return rr && rr->familiarity > 45 ? P(i).given : fullName(i);
  };
  auto pair = [&]() { return blamed == reader && reader >= 0 ? nm(e.b, true) + " and I" : nm(blamed, true) + " and " + nm(e.b, true); };
  auto was = [&](Id i) { return std::string(reader != None && i == player_ && i >= 0 ? " were " : " was "); };
  if (reader < 0 && e.b >= 0 && e.a >= 0 && (e.kind == Ev::Wedding || e.kind == Ev::Betrothal || e.kind == Ev::Courting)) return birthName(e.a) + " and " + birthName(e.b) + (e.kind == Ev::Wedding ? " were married at the temple" + weddingWay(e) : e.kind == Ev::Betrothal ? " are to be married" : " started courting");
  std::string A = nm(blamed, true), B1 = nm(e.b, false), Bs = nm(e.b, true);
  std::string pl = e.place >= 0 ? L(e.place).name : "";
  if (e.place >= 0 && L(e.place).kind == PlaceKind::House) pl = "a house";
  if (pl.rfind("Watch", 0) == 0 || pl.rfind("Town", 0) == 0 || pl.rfind("Temple", 0) == 0 || pl.rfind("School", 0) == 0 || pl.rfind("Deepvein", 0) == 0) pl = "the " + pl;
  const std::string side = powers_ && e.power >= 0 ? powers_->list[static_cast<size_t>(e.power)].name : "somebody";
  std::string t;
  const int house = e.kind >= Ev::HostCame ? clampi(static_cast<int>(e.amount), 0, 1) : 0;
  switch (e.kind) {
    case Ev::Birth: { const Person& c = P(e.a); Id dad = c.father; if (reader >= 0 && reader == dad && e.b >= 0) t = "my daughter " + c.given + " was born", t = c.female ? t : "my son " + c.given + " was born"; else if (reader == e.b && reader >= 0) t = std::string("I had a baby ") + (c.female ? "girl" : "boy") + ", " + c.given; else t = Bs + (dad >= 0 && reader < 0 ? " and " + fullName(dad) : "") + " had a baby " + (c.female ? "girl" : "boy") + ", " + c.given; break; }
    case Ev::Death: t = nm(e.a, true) + " died" + (reader < 0 ? ", aged " + std::to_string(e.a >= 0 ? trueAge(P(e.a)) : static_cast<int>(e.amount)) : ""); break;
    case Ev::Wedding: t = pair() + " were married at the temple" + weddingWay(e); if (reader < 0 && e.a >= 0 && e.b >= 0) { const Folk x = P(e.a).folk, y = P(e.b).folk; if (x != y && !(bretonnian(x) && bretonnian(y))) t += ", " + anFolk(x) + " and " + anFolk(y); } break;
    case Ev::Betrothal: t = pair() + " are to be married"; break;
    case Ev::Courting: t = pair() + " started courting"; break;
    case Ev::Breakup: t = pair() + " went their separate ways"; break;
    case Ev::Quarrel: t = A + " quarrelled with " + B1 + (e.amount > 2.5f ? " about the Concord" : e.amount > 1.5f ? " about the Union" : e.amount > 0.5f ? " about the crown" : ""); break;
    case Ev::Fight: t = A + " came to blows with " + B1 + (pl.empty() ? "" : " at " + pl); break;
    case Ev::Theft: t = (blamed < 0 ? "Someone" : A) + " stole " + coins(e.amount) + " from " + pl; break;
    case Ev::Arrest: t = A + was(blamed) + "arrested by the watch"; break;
    case Ev::Gift: t = A + (e.amount > 0 ? " gave " + B1 + " " + coins(e.amount) : " gave " + B1 + " a gift"); break;
    case Ev::Insult: t = A + " insulted " + B1; break;
    case Ev::Hired: t = A + " took a job at " + pl; break;
    case Ev::LaidOff: t = A + was(blamed) + "let go from " + pl; break;
    case Ev::Quit: t = A + " left the job at " + pl; break;
    case Ev::Opened: t = e.a < 0 ? "a new building stands open in " + name_ : A + (e.amount > 0.5f ? " opened " + pl + ", new from the ground up" : " took over " + pl + " and opened its doors again"); break;
    case Ev::Closed: t = upperFirst(pl) + " closed its doors"; break;
    case Ev::Arrived: t = A + (e.b >= 0 ? " and " + Bs : "") + " arrived in " + name_; break;
    case Ev::Left: t = A + (e.amount > 1 ? " and family" : "") + " left " + name_ + " for good"; break;
    case Ev::FellIll: t = nm(e.a, true) + " fell ill"; break;
    case Ev::Recovered: t = nm(e.a, true) + " recovered"; break;
    case Ev::Fire: t = upperFirst(pl) + " caught fire" + (blamed >= 0 ? ", and they say " + A + " started it" : ""); break;
    case Ev::FireOut: t = "The fire at " + pl + (e.amount >= 1 ? " burned it to the ground" : e.amount > 0.5f ? " was put out, but the place is badly burned" : " was put out in time"); break;
    case Ev::Rescue: t = A + " pulled " + B1 + " out of the fire at " + pl; break;
    case Ev::Festival: t = std::string(kind_ == SiteKind::Village ? "The village celebrated " : kind_ == SiteKind::City ? "The city celebrated " : "The town celebrated ") + festivalName(dateOf(e.t).season); break;
    case Ev::Mastery: t = A + was(blamed) + "named a master of the craft at " + pl; break;
    case Ev::CameOfAge: t = A + " came of age"; break;
    case Ev::Reconciled: t = pair() + " made peace"; break;
    case Ev::HarvestFailed: t = "The harvest failed"; break;
    case Ev::HarvestGood: t = "The best harvest in years came in"; break;
    case Ev::HouseBuilt: t = "The builders finished a new house"; break;
    case Ev::Elected: t = A + was(blamed) + (kind_ == SiteKind::Village ? "chosen as village elder" : "chosen as mayor"); break;
    case Ev::Inherited: t = A + (e.b >= 0 ? " took over " + pl + " from " + B1 : " took charge of " + pl); break;
    case Ev::Helped: t = A + " helped " + B1 + " with the work"; break;
    case Ev::Threat: t = A + " threatened " + B1; break;
    case Ev::DreamCameTrue: { static const char* d[] = {"run a business of their own", "find love", "raise a family", "master a craft", "become wealthy", "see the world", "earn the town's respect", "live quietly and well"}; t = A + " got what they had always wanted: to " + d[clampi(static_cast<int>(e.amount), 0, 7)]; if (reader == e.a && reader >= 0) t = std::string("I finally did what I had always wanted: to ") + d[clampi(static_cast<int>(e.amount), 0, 7)]; break; }
    case Ev::Fever: t = "A fever began spreading"; break;
    case Ev::Repaid: t = A + " paid back what was owed to " + B1; break;
    case Ev::Freed: t = A + was(blamed) + "let out of the cells"; break;
    case Ev::Caravan: t = "The weekly caravan came through"; break;
    case Ev::Rumour: { static const char* r[] = {"has been cheating people at dice", "waters down what they sell", "speaks ill of everyone behind their backs"}; t = nm(e.b, true) + " " + r[e.id % 3]; break; }
    case Ev::Joined: t = A + " swore to " + side; break;
    case Ev::Defected: t = A + " turned their back on " + side; break;
    case Ev::Alms: t = A + " gave out coin to the poor in the name of " + side; break;
    case Ev::Feast: t = upperFirst(side) + " paid for everyone's supper at " + pl; break;
    case Ev::Bribed: t = e.amount > 0 ? A + " bought " + B1 + " for " + side : A + " tried to buy " + B1 + " for " + side + " and was shown the door"; break;
    case Ev::Extorted: t = A + " told " + B1 + (reader == e.b && reader >= 0 ? " to start paying " : " to start paying ") + side; break;
    case Ev::Raided: t = upperFirst(side) + " stopped " + (reader == e.b && reader >= 0 ? "my" : Bs + "'s") + " cart on the road and took what they liked"; break;
    case Ev::Bought: t = A + " bought " + pl + " from " + B1 + (e.power >= 0 ? " with money from " + side : ""); break;
    case Ev::Strike: t = "The workers at " + pl + " put down their tools until " + Bs + " paid them more"; break;
    case Ev::Murdered: t = blamed < 0 ? Bs + was(e.b) + "found murdered" : A + " murdered " + B1; break;
    case Ev::Pact: t = upperFirst(side) + (e.amount > 0 ? " made peace with their rivals" : " made a pact"); break;
    case Ev::Seized: t = A + " took the High Hall for " + side; break;
    case Ev::Toppled: t = A + " threw the lord out of the High Hall"; break;
    case Ev::Mauled: { const std::string what = beastText(static_cast<int>(e.amount), false); const bool road = e.place >= 0 && L(e.place).kind == PlaceKind::Gate; t = Bs + was(e.b) + (e.amount >= static_cast<float>(kFatal) ? "killed by " : "mauled by ") + what + (road ? " on the road" : e.place >= 0 ? " at " + pl : ""); if (reader == e.b && reader >= 0) t = upperFirst(what) + " nearly killed me" + (road ? " on the road" : " at " + pl); break; }
    case Ev::Preyed: t = upperFirst(beastText(static_cast<int>(e.amount), false)) + " took livestock from " + pl + " in the night"; break;
    case Ev::Trampled: t = upperFirst(beastText(static_cast<int>(e.amount), false)) + " got into the crops at " + pl; break;
    case Ev::Faced: t = A + " met " + beastText(static_cast<int>(e.amount), false) + (e.place >= 0 && L(e.place).kind != PlaceKind::Gate ? " at " + pl : " on the road") + " and stood their ground"; if (blamed == reader && reader >= 0) t = "I met " + beastText(static_cast<int>(e.amount), false) + " and I stood my ground"; break;
    case Ev::Fled: t = A + " went out after " + beastText(static_cast<int>(e.amount), true) + " and came back beaten"; break;
    case Ev::Bounty: t = A + " put a price on " + beastText(static_cast<int>(e.amount), true); break;
    case Ev::Slain: t = A + " killed " + beastText(static_cast<int>(e.amount), true); break;
    case Ev::Delved: { const int k = static_cast<int>(e.amount) % 8; const std::string in = markName(static_cast<int>(e.amount) / 8); t = k == 1 ? A + " came back from " + in + " with something old and worth having" : k == 2 ? A + " laid the dead to rest at " + in : k == 3 ? A + " went into " + in + " and came back hurt" : A + " went into " + in + " and came back with nothing"; break; }
    case Ev::Vanished: t = Bs + " went to " + markName(static_cast<int>(e.amount)) + " and did not come back"; break;
    case Ev::Perished: t = Bs + " died in " + markName(static_cast<int>(e.amount)); break;
    case Ev::Rescued: t = A + " brought " + B1 + " out of " + markName(static_cast<int>(e.amount)) + " alive"; break;
    case Ev::Returned: t = A + " gave " + B1 + " something that belonged to " + (past_ && e.amount >= 0 && e.amount < static_cast<float>(past_->figures.size()) ? past_->nameOf(static_cast<int32_t>(e.amount)) : std::string("their family")); break;
    case Ev::Wonder: {
      static const char* const did[] = {" laid hands on ", " saw what nobody could have seen", " called the rain, and it came", " spoke with the dead", "", " told a fire to stop, and it did", " enchanted something, and it hums", " put a ward on a house", " made the crops stand up", " made the whole room look better than it was"}; const int what = static_cast<int>(e.amount), g = clampi(what % 16, 0, kSchools - 1);
      t = what >= 16 ? A + " did something to " + (e.b >= 0 ? B1 : std::string("somebody")) + " that nobody can explain" : g == 0 ? A + did[0] + B1 + ", and " + (e.b == reader && reader >= 0 ? "I was" : e.b == player_ && reader != None ? "you were" : "they were") + " well again" : A + did[g]; break; }
    case Ev::Blessed: t = A + " blessed everyone who came to the temple"; break;
    case Ev::Cursed: t = blamed < 0 ? (reader == e.b && reader >= 0 ? std::string("somebody has cursed me") : Bs + was(e.b) + "cursed, and nobody knows by whom") : A + " put a curse on " + B1; break;
    case Ev::Accused: t = A + " stood up in the square and called " + B1 + " a witch"; break;
    case Ev::Cleared: t = "The town heard the case against " + B1 + ", and let " + (reader == e.b && reader >= 0 ? "me" : e.b == player_ && reader != None ? "you" : "them") + " be"; break;
    case Ev::Banished: t = "The town drove " + B1 + " out for witchcraft"; break;
    case Ev::CameBack: t = A + was(blamed) + "let back into " + name_; break;
    case Ev::Haunted: t = nm(e.b, true) + " has been seen in the house, though we buried them"; if (reader == None) t = Bs + " was seen at home, days after dying"; break;
    case Ev::Laid: t = blamed < 0 ? "The ghost of " + fullName(e.b) + " is at rest" : A + " talked to the ghost of " + fullName(e.b) + ", and it went"; break;
    case Ev::Crafted: t = A + " made " + (e.tale.empty() ? "something" : e.tale) + ", as good as any seen here"; break;
    case Ev::Made: t = A + " gave " + B1 + " " + (e.tale.empty() ? "something" : e.tale) + " they had made themselves"; break;
    case Ev::Poisoned: t = blamed < 0 ? B1 + " was poisoned" : A + " poisoned " + B1 + (e.tale.empty() ? "" : " with " + e.tale); break;
    case Ev::Raised: t = A + " built a house in " + name_ + " with their own hands"; break;
    case Ev::Founded: t = A + " drove a stake into bare ground and called it " + name_; break;
    case Ev::Grew: t = name_ + (e.amount > 1.5f ? " has enough people to be called a village" : " has grown from a camp into a hamlet"); break;
    case Ev::Settled: t = e.amount > 1 ? A + " picked up where somebody else left off" : A + (e.amount > 0 ? " bought a house" : " took a room") + " in " + name_; break;
    case Ev::Evicted: t = A + was(blamed) + "put out for not paying the rent"; break;
    case Ev::Jilted: t = blamed == reader && reader >= 0 ? "I left " + B1 + " standing at the temple" : A + " never came to the temple, and left " + B1 + " standing there"; break;
    case Ev::Adopted: t = A + " gave a home to " + (e.b >= 0 ? B1 : std::string("a child")) + ", who had nobody"; break;
    case Ev::Spoke: { static const char* const what[] = {"for House %", "for House %", "for peace", "for leaving the Concord", "for staying in the Concord", "for joining the Union", "against the Union"}; const int k = clampi(static_cast<int>(e.amount), 0, 6); std::string w = what[k]; if (k < 2) w.replace(w.find('%'), 1, lore::kNoble[k]); t = A + " stood up and spoke " + w; break; }
    case Ev::Levied: t = "The Empire's collectors took " + coins(e.amount) + " from " + name_; break;
    case Ev::BoughtUp: t = std::string("A stranger bought up all the ") + (e.amount == static_cast<float>(Good::Wood) ? "charcoal" : "flour") + " in " + name_ + ", and would not say who for"; break;
    case Ev::Enlisted: t = A + " took the coin and went for a soldier, with " + bannerName(static_cast<int>(e.amount)); break;
    case Ev::FellInWar: t = B1 + " was killed in the war, fighting for " + bannerName(static_cast<int>(e.amount)); break;
    case Ev::HomeFromWar: t = A + " came home from soldiering"; break;
    case Ev::WarBegan: t = "War has come to " + std::string(lore::kLand); break;
    case Ev::Crowned: t = std::string("House ") + lore::kNoble[clampi(static_cast<int>(e.amount), 0, 1)] + " has the crown"; break;
    case Ev::Tried: { static const char* const how[] = {"", "fined", "made to pay for the damage", "put in the stocks", "set to work it off", "sent to prison", "made to pay a blood-price", "", ""}; t = A + was(blamed) + "found guilty and " + how[clampi(static_cast<int>(e.amount), 1, 6)]; break; }
    case Ev::Acquitted: t = B1 + was(e.b) + "tried, and walked free"; break;
    case Ev::Hanged: t = B1 + was(e.b) + "hanged for murder"; break;
    case Ev::Outlawed: t = B1 + was(e.b) + "sent into exile by the court"; break;
    case Ev::Righted: t = B1 + was(e.b) + "cleared, after being punished for something somebody else did"; break;
    case Ev::LampCarried: t = grownText(e, A); break;
    case Ev::Named: t = namingText(e, A); break;
    case Ev::SwornKin: t = pair() + " swore themselves kin"; break;
    case Ev::RingCracked: t = "The ring that " + pair() + " forged together cracked, and they will wait a year"; break;
    case Ev::Won: t = A + " won " + contestName(static_cast<Contest>(clampi(static_cast<int>(e.amount), 0, kContests - 1))) + " at " + festivalName(dateOf(e.t).season); break;
    case Ev::Cheated: t = A + was(blamed) + "caught cheating " + B1 + " at dice"; break;
    case Ev::Attempted: t = blamed < 0 ? (reader == e.b && reader >= 0 ? std::string("somebody tried to kill me") : "Somebody tried to kill " + B1) : A + " tried to kill " + B1; break;
    case Ev::Waited: t = Bs + "'s dog won't come away from the " + (e.amount > 0.5f ? "gate" : "door"); break;
    case Ev::TakenIn: t = A + " took in " + (e.b >= 0 ? B1 + "'s dog" : std::string("a dog that nobody was coming back for")); break;
    case Ev::Tamed: t = A + " came home with a tame " + kinName(static_cast<Kin>(clampi(static_cast<int>(e.amount), 0, kKins - 1))); break;
    case Ev::Bitten: t = B1 + was(e.b) + "hurt by " + kinGroup(static_cast<int>(e.amount)) + " of their own"; break;
    case Ev::Beaten: t = A + " beat " + kinGroup(static_cast<int>(e.amount)) + " in front of everyone"; break;
    case Ev::HostCame: t = std::string(causeName(house)) + "'s army came to " + name_; break;
    case Ev::GatesShut: t = name_ + " shut its gate against " + causeName(house); break;
    case Ev::GateOpened: t = (blamed >= 0 ? A + " opened the gate of " + name_ + " in the night, and let in " : e.a >= 0 ? "Somebody opened the gate of " + name_ + " in the night, and let in " : name_ + " opened its gate to ") + causeName(house); break;
    case Ev::TownTaken: t = std::string(causeName(static_cast<int>(e.amount) % 2)) + (e.amount >= 4 ? " took " + name_ + " by storm" : e.amount >= 2 ? " was let into " + name_ + " on terms" : "'s flag went up over " + name_); break;
    case Ev::SiegeLifted: t = std::string(causeName(house)) + "'s army gave up, and left " + name_ + " alone"; break;
    case Ev::Battled: t = std::string(causeName(house)) + " won a battle in the fields outside " + name_; break;
    case Ev::Defended: t = name_ + " threw " + causeName(house) + "'s army back off its wall"; break;
    case Ev::CutDown: t = B1 + was(e.b) + "killed when " + name_ + " was stormed"; break;
    case Ev::Quartered: t = "The army took " + coins(e.amount) + " out of the chest in " + name_; break;
    case Ev::StoodFast: t = A + (e.amount > 1.5f ? " talked the captain into paying for what the army takes" : e.amount > 0.5f ? " worked on the wall with everybody else" : " stood on the wall when it mattered"); break;
    case Ev::CarriedOut: t = A + " carried the wounded out of the battle, whoever they belonged to"; break;
    case Ev::Championed: t = A + " fought one against one so that two armies wouldn't have to" + (e.amount > 0.5f ? ", and won" : ", and lost"); break;
    case Ev::Smuggled: t = A + " brought bread in through the lines"; break;
    case Ev::Buried: t = A + " helped to bury the dead"; break;
    case Ev::SpireDark: t = "The light in the Lantern Spire didn't come on"; break;
    case Ev::SpireLit: t = "The Lantern Spire is lit again"; break;
    case Ev::PeaceMade: t = A + " carried the letters that ended the war"; break;
    case Ev::GotUp: t = A + " died, and then got up again"; break;
    case Ev::PassedOn: t = A + (e.b >= 0 ? " handed everything over to " + B1 : std::string(" laid down their work")); break;
    default: t = "Something happened"; break;
  }
  return upperFirst(t);
}

std::string Town::say(Id speaker, Topic topic, Id about) const {
  const Person& p = P(speaker); const int day = today(), a = ageOn(p, day);
  static const Rel stranger{};
  const Rel* rp = player_ >= 0 ? findRel(speaker, player_) : nullptr; const Rel& r = rp ? *rp : stranger;
  Say s{mix64(static_cast<uint64_t>(speaker) * 977u + static_cast<uint64_t>(topic) * 13u + static_cast<uint64_t>(now_ / 7) + static_cast<uint64_t>(about + 2) * 101u)};
  const bool terse = p.trait[Sociability] < -0.25f, warm = p.trait[Kindness] > 0.25f, gruff = p.trait[Kindness] < -0.3f, nervous = p.trait[Worry] > 0.35f;
  const bool cold = r.affection < -20 || r.fear > 45;
  std::string you = player_ >= 0 && r.familiarity > 18 ? P(player_).given : "stranger";
  auto end = [&](std::string t) { return t; };
  auto hiAt = [&]() { int m = static_cast<int>(now_ % kDay); return std::string(m < hm(12) && m > hm(4) ? "Morning" : m < hm(18) && m > hm(4) ? "Good day" : "Evening"); };
  auto worstMemory = [&]() -> const Memory* { const Memory* b = nullptr; float v = 0.22f; for (const Memory& k : p.memories) if (std::fabs(k.feeling) * k.strength > v && findEvent(k.event)) { v = std::fabs(k.feeling) * k.strength; b = &k; } return b; };
  if (a < 3) return s.pick({"(stares at you with enormous eyes)", "(says something that is almost a word)", "(holds out a very damp wooden horse)"});
  if (outcast() && r.affection < 35 && !p.visitor && topic != Topic::Farewell) return s.pick({"I'm not to speak to you. You know why.", "You were told to go.", "(looks straight through you)", "Not here. Not with people watching.", "The temple might hear you out. I won't."});
  if (cold && topic != Topic::Greeting && topic != Topic::Farewell) {
    // They say why, if they have a reason.
    for (const Memory& k : p.memories) { const Event* e = findEvent(k.event); if (e && k.blamed == player_ && player_ >= 0 && impactOf(e->kind).moral < -0.1f) return (k.firsthand ? "I remember what happened. " : "I heard about you. ") + describe(*e, k.blamed, speaker) + (k.from >= 0 ? ". " + P(k.from).given + " told me." : ".") + s.pick({" We have nothing to talk about.", " So no, I'd rather not.", " Leave me be."}); }
    return s.pick({"I've nothing to say to you.", "Find someone else to bother.", "No."});
  }
  switch (topic) {
    case Topic::Past: return oldStory(p, about);
    case Topic::Wilds: return wildTalk(p);
    case Topic::Depths: return deepTalk(p);
    case Topic::Magic: return magicTalk(p);
    case Topic::Sights: return sightTalk(p);
    case Topic::Tastes: return tasteTalk(p);
    case Topic::Crown: return strifeTalk(p);
    case Topic::Peoples: return folkTalk(p);
    case Topic::Law: return lawTalk(p);
    case Topic::Customs: return customTalk(p);
    case Topic::Pets: return petTalk(p);
    case Topic::Hands: { const Rel* k = player_ >= 0 ? findRel(p.id, player_) : nullptr; return handTalk(p, k && k->trust > 55 && k->affection > 45); }
    case Topic::Faith: return faithTalk(p, r.trust > 55);
    case Topic::Power: return powerTalk(p, r.trust > 32 || (powers_ && p.faction >= 0 && powers_->mine == p.faction));
    case Topic::Greeting: {
      if (player_ >= 0 && a >= 14 && r.familiarity < 18) if (const Past* g = grudgeStory(p, P(player_))) { const Teller tl = teller(p); return "A " + P(player_).family + ". You've some nerve. " + past_->tell(*g, &tl) + "."; }
      if (const std::string t = originTalk(p); !t.empty()) return t;
      if (const std::string t = backTalk(p); !t.empty()) return t;
      if (const std::string t = spireTalk(p); !t.empty()) return t;
      if (const std::string t = dogTalk(p); !t.empty()) return t;
      if (const std::string t = nearTalk(p); !t.empty()) return t;
      if (life_ && !life_->line.empty() && a >= 14 && !cold && r.familiarity < 30) if (const Id before = localOf(life_->line.back().soul); before >= 0 && before != speaker) if (const Rel* old = findRel(speaker, before); old && std::fabs(old->affection) > 25) {
        const std::string n = P(before).given; const bool gone = !P(before).alive; std::string t = old->affection > 0 ? (gone ? s.pick({"You're %'s, aren't you? You stand the same way.", "I miss %. Come in, if you need anything.", "% did right by me once. I don't forget."}) : s.pick({"You're %'s, aren't you? You stand the same way.", "Tell % I was asking.", "% did right by me once. I don't forget."})) : s.pick({"You're %'s. I'd hoped I was done with your lot.", "I'll say to you what I said to %. Keep walking.", "% owed this town an apology. I suppose that's yours now."});
        return t.replace(t.find('%'), 1, n); }
      if (p.act.kind == Act::Jail) return s.pick({"Come to stare? Go on, then.", "Unless you've a key, there's not much you can do for me."});
      if (player_ >= 0 && a >= 14 && r.familiarity < 10 && !p.visitor && s.pick({"y", "", ""})[0]) { const Folk f = P(player_).folk; const float v = folkView(p.folk, f); auto with = [](std::string t, const std::string& w) { const size_t k = t.find('%'); return k == std::string::npos ? t : t.replace(k, 1, w); };
        if (f == p.folk && !bretonnian(f)) return with(s.pick({"Another one of us! I thought I was the only % for miles.", "Oh, thank goodness. Somebody who'll understand when I complain."}), folkInfo(f).one);
        if (v < -0.1f && p.trait[Openness] + p.trait[Kindness] < 0.1f) return with(s.pick({"We don't get many % here. I'm only saying.", "I've nothing against %. I'm just going to stand here while you look round.", "So that's what % look like. Well. I suppose you have to be somewhere."}), folkInfo(f).many);
        if (v > 0.2f) return f == Folk::Gnome ? "A gnome! Lovely. You can look at anything but the powder." : "Oh, " + anFolk(f) + ". Come in, come in. I never worry about " + std::string(folkInfo(f).many) + "."; }
      if (cold) return s.pick({"You. What do you want?", "Hm. Say it and go.", "I was hoping you'd walk past."});
      if (p.visitor) return hiAt() + (r.familiarity > 18 ? ", " + you + ". " : ". ") + s.pick({"I'm not from here either.", "Don't ask me the way, I'm only visiting.", "Long road, but a fine day for it."});
      if (a < 14) return s.pick({"Hello! Are you an adventurer?", "I'm not supposed to talk to strangers. What's your name?", "Want to see a beetle?", "Did you come on the caravan?"});
      if (p.illness > 0.35f) return "Forgive me if I don't get up. I've been poorly.";
      int m = static_cast<int>(now_ % kDay); std::string hi = m < hm(12) && m > hm(4) ? "Morning" : m < hm(18) && m > hm(4) ? "Good day" : "Evening";
      if (const Culture from = cultureOf(p.folk); from != Culture::Bretonnia && r.affection > -5 && p.id % 2 == 0) { const bool own = player_ >= 0 && cultureOf(P(player_).folk) == from; const std::string say_ = waysOf(from).hello;
        return say_ + (own ? s.pick({" You know the answer to that one.", " It's good to say it to somebody who knows."}) : r.familiarity < 18 ? s.pick({" That's how we say hello. You don't have to answer.", " It means hello, where my people are from.", " (They wait to see whether you know the answer.)", ""}) : " " + upperFirst(you) + "! " + s.pick({"Back again?", "Keeping busy?"})); }
      if (r.affection > 40) return hi + ", " + you + "! " + s.pick({"I was hoping I'd see you.", "Come here, sit a moment.", "You look well. How are you getting on?"});
      if (r.familiarity > 18) return (p.id % 3 ? hi : std::string("Good road")) + ", " + you + "." + (terse ? "" : s.pick({" Back again?", " Keeping busy?", " Good to see a face I know."}));
      if (terse) return hi + "." + s.pick({"", " Help you?", " You're new."});
      return gruff ? s.pick({"New here, are you? Mind the mud.", "Yes? I'm busy."}) : hi + s.pick({", stranger. Welcome to ", "! First time in ", ". You'll be new to "}) + name_ + "." + (warm ? " Ask if you need anything." : "");
    }
    case Topic::Self: {
      std::string t = "I'm " + fullName(speaker) + (r.familiarity < 18 ? ". " : ", as you know. ");
      if (a < 14) return t + "I'm " + std::to_string(a) + ". " + (p.trait[Openness] > 0 ? "I'm going to see the whole world when I'm big." : "I like it here.") + " I like " + hobbyName(p.hobby) + " best.";
      if (p.visitor) return t + "I live in " + siteName(p.livesIn) + ". " + (p.errand == Errand::Trade ? "I drive the cart between here and there, so if there's news, I've usually heard it." : p.errand == Errand::Kin && p.host >= 0 ? "I'm staying with " + P(p.host).given + " for a few days." : "I came in for the market.");
      std::string job = jobTitle(p);
      t += p.business >= 0 ? "I'm " + (job.rfind("mayor", 0) == 0 || job.rfind("captain", 0) == 0 ? "the " + job : an(job)) + ". " : a >= 64 ? "My working days are done, thank the Star. " : p.children.empty() ? "I'm between jobs just now. " : "I look after the house. ";
      bool born = true; for (const LifeNote& l : p.life) { const Event* e = findEvent(l.event); if (e && e->kind == Ev::Arrived) born = false; }
      t += born ? "Lived in " + name_ + " all my life. " : "I came here from elsewhere, and stayed. ";
      if (powers_ && p.faction >= 0 && !secretive(p)) { const Power& w = powers_->list[static_cast<size_t>(p.faction)]; t += p.rank == Leader ? "I speak for " + w.name + ". " : p.rank == Captain ? "I look after things here for " + w.name + ". " : "I'm sworn to " + w.name + ". "; }
      if (!terse) t += std::string("When I have an hour to myself, it's ") + hobbyName(p.hobby) + ".";
      return end(t);
    }
    case Topic::Work: {
      if (a < 14) return "I have to go to school. " + s.pick({"We did sums. I hate sums.", "The teacher knows about dragons.", "I'm quite good at letters."});
      if (p.visitor) return p.errand == Errand::Trade ? s.pick({"I haul whatever they're short of. The road pays better than the counter.", "Load, drive, unload, drink, drive home. That's the work.", "Prices decide where I go. I only hold the reins."}) : "That's all back in " + siteName(p.livesIn) + ". I'm here to forget it for a day.";
      if (p.business < 0) return a >= 64 ? "I've done my share. Others can lift the heavy things now." : p.joblessDays > 40 ? "There's no work for me here. " + std::to_string(p.joblessDays / 7) + " weeks I've been asking." : "Nothing steady at present. Something will turn up.";
      const Business& b = B(p.business); float sk = p.skill[static_cast<int>(b.kind)]; bool boss = b.owner == p.id;
      std::string t = "I " + std::string(boss ? "run " : "work at ") + (b.name.find("'s ") != std::string::npos ? (boss && b.name.rfind(p.family, 0) == 0 ? "my own " + lower(placeKindName(b.kind)) : b.name) : (b.name.rfind("The ", 0) == 0 ? b.name : "the " + b.name)) + ". ";
      t += sk > 80 ? "I'm as good at it as anyone you'll meet. " : sk > 45 ? "I know what I'm doing by now. " : "I'm still learning, truth be told. ";
      if (boss && !b.civic) t += b.coin < 60 ? s.pick({"Money's very tight. I lie awake over it.", "If things don't pick up, I'll have to let someone go."}) : b.coin > 550 ? "Business is good. Better than I tell people." : "We get by.";
      else if (!boss && b.owner >= 0) { const Rel* o = findRel(speaker, b.owner); float f = o ? o->affection : 0; t += f > 35 ? P(b.owner).given + "'s good to work for." : f < -20 ? "Between us, I can't stand " + P(b.owner).given + "." : P(b.owner).given + " pays on time, which is what matters."; }
      static const int needs[kBizKinds] = {-1,-1,0,1,4,-1,0,-1,9,-1,11,12,8,-1,-1,-1,-1,-1,-1,-1};
      int g = needs[static_cast<int>(b.kind)];
      if (g >= 0 && price_[g] > goodInfo(static_cast<Good>(g)).base * 1.35f) t += std::string(" And the price of ") + goodInfo(static_cast<Good>(g)).name + " is ruinous.";
      return t;
    }
    case Topic::Family: {
      std::string t;
      if (p.partner >= 0) { const Rel* q = findRel(speaker, p.partner); float f = q ? q->affection : 0; std::string n = P(p.partner).given; t += p.bond == Bond::Married ? (f > 55 ? n + " and I are married, and I'd do it again tomorrow. " : f > 5 ? "I'm married to " + n + ". We rub along. " : "I'm married to " + n + ". Ask me about something else. ") : p.bond == Bond::Betrothed ? n + " and I are getting married! " : "I've been seeing " + n + (f > 40 ? ". I think it might be serious. " : ". Early days. "); }
      int kids = 0; std::string names; for (Id c : p.children) if (P(c).alive) { if (kids) names += ", "; names += P(c).given; ++kids; }
      if (kids) t += kids == 1 ? "One child, " + names + ". " : std::to_string(kids) + " children: " + names + ". ";
      for (Id c : p.children) if (!P(c).alive) { t += "We lost " + P(c).given + ". "; break; }
      if (p.mother >= 0 || p.father >= 0) { bool ma = p.mother >= 0 && P(p.mother).alive, pa = p.father >= 0 && P(p.father).alive; t += ma && pa ? "My parents are both still with us." : ma ? "My mother " + P(p.mother).given + " is still going strong." : pa ? "My father " + P(p.father).given + " is still going strong." : (kind_ == SiteKind::City || p.visitor ? "My parents are both gone now." : "My parents are in " + placeCalled(PlaceKind::Graveyard) + " now."); }
      if (past_ && a >= 12 && !terse) {  // someone in the family worth mentioning
        const Teller tl = teller(p); const Past* best = nullptr; int top = 1;
        for (int32_t f : tl.line) if (f >= 0) for (const Past& e : past_->events) if ((e.who == f || e.foe == f) && e.kind != PastKind::HouseCame && e.weight > top) { top = e.weight; best = &e; }
        if (best) t += (t.empty() || t.back() == ' ' ? "" : " ") + past_->tell(*best, &tl) + (best->rival >= 0 ? ". We don't forget." : ". It's in the blood, you see.");
        else if (const int h = tl.house; h >= 0 && past_->houses[static_cast<size_t>(h)].since > 0) t += (t.empty() || t.back() == ' ' ? "" : " ") + std::string("There has been ") + an(p.born) + " here since the year " + std::to_string(past_->houses[static_cast<size_t>(h)].since) + ".";
      }
      return t.empty() ? (terse ? "Just me." : "It's just me. I've got used to the quiet.") : t;
    }
    case Topic::Feelings: {
      std::string t = p.mood > 32 ? s.pick({"Honestly? Happy. ", "I can't complain, and I've tried. "}) : p.mood > 0 ? s.pick({"Well enough. ", "Not bad. "}) : p.mood > -28 ? s.pick({"I've been better. ", "A bit low, if you want the truth. "}) : s.pick({"Not good. Not good at all. ", "I don't know how to answer that kindly. "});
      if (p.food < 30) t += "I haven't eaten properly today. ";
      if (houseOf(p).coin < 20 && a >= 16) t += "We're nearly out of money. ";
      if (const Memory* k = worstMemory()) { const Event* e = findEvent(k->event); int ago = day - k->day; std::string d = describe(*e, k->blamed, speaker) + "."; t += k->feeling > 0 ? (ago < 5 ? "You'll have heard. " + d : d + " I still think about that day.") : (ago < 5 ? "It's all very fresh. " + d : d + " I can't put it down."); }
      else if (p.social < 35) t += "I'd like more company, I think.";
      else if (nervous) t += "I worry. I always have.";
      return t;
    }
    case Topic::News: {
      const int pickd = newsFor(p);
      if (pickd < 0) { for (const Memory& k : p.memories) if (k.toldPlayer) return s.pick({"That's all I've heard.", "You know as much as I do now.", "I've told you everything worth telling."}); return s.pick({"Nothing worth the breath.", "Quiet, for once.", "If anything's happened, nobody told me."}); }
      const Memory& k = p.memories[static_cast<size_t>(pickd)]; const Event& e = *findEvent(k.event);
      std::string t = k.firsthand ? (e.a == speaker || e.b == speaker ? "" : s.pick({"I saw it myself. ", "I was there. "})) : (k.from >= 0 && P(k.from).alive ? P(k.from).given + s.pick({" told me this. ", " says so, anyway. ", " was telling me. "}) : "People are saying it. ");
      if (e.weight >= 3 && k.blamed != speaker) t = s.pick({"Both moons! ", "Nine and nine, have you heard? ", ""}) + t;
      t += describe(e, k.blamed, speaker) + ".";
      if (e.kind == Ev::Theft && k.blamed < 0 && e.tale.empty()) t += s.pick({" Nobody knows who.", " Nobody knows who.", " Nobody knows who, and Vask take them."});
      if (e.kind == Ev::Theft && k.blamed >= 0 && !k.firsthand) t += k.retellings > 1 ? " That's the story going round, at least." : "";
      if (e.kind == Ev::Death && k.feeling < -0.3f) t += " I still can't believe it.";
      if (k.blamed >= 0 && k.blamed != speaker && k.blamed != player_ && impactOf(e.kind).moral < -0.3f) { const Rel* q = findRel(speaker, k.blamed); t += q && q->affection > 25 ? " I can't square it with the " + P(k.blamed).given + " I know." : " I'd keep my distance."; }
      return t;
    }
    case Topic::Dream: {
      if (a < 14) return s.pick({"I'm going to be a knight. Or a baker.", "I want a horse. A real one.", "I want to find out what's past the horizon."});
      switch (p.dream) {
        case Dream::OwnBusiness: return "I want my own name over a door. " + std::string(houseOf(p).coin > 260 ? "I've nearly saved enough, too." : "It takes coin I haven't got, but I'm patient.");
        case Dream::FindLove: { if (p.partner >= 0) return "A life with " + P(p.partner).given + ". That's all of it."; const Rel* best = nullptr; for (const Rel& q : p.rels) if (q.attraction > 15 && q.other != player_ && P(q.other).alive && (!best || q.attraction > best->attraction)) best = &q; return best && r.trust > 10 ? "Promise you won't repeat it? I've had my eye on " + P(best->other).given + "." : "Somebody to come home to. Is that a foolish thing to say out loud?"; }
        case Dream::RaiseFamily: return "A full table and too much noise. That's what I want.";
        case Dream::MasterCraft: return "To be the best at what I do. I want people to travel here for it.";
        case Dream::Wealth: return "Money. People who say it doesn't matter have always had some.";
        case Dream::SeeWorld: return "To leave. Not because it's bad here. Because I've never seen what's past the horizon.";
        case Dream::BeRespected: return "I'd like people to stand a little straighter when I walk in. Because I earned it.";
        default: return "A quiet life, a warm hearth, nobody shouting. I may even have it already.";
      }
    }
    case Topic::About: {
      if (about < 0) return "Who?";
      if (about == speaker) return end("What about me?");
      const Person& q = P(about); const Rel* o = findRel(speaker, about);
      if (about == player_) return r.affection > 30 ? "You? I like you. I don't say that to everyone." : r.familiarity < 10 ? "I hardly know you." : "I haven't made up my mind about you.";
      if (!o) return "I know the name. Not much more than that.";
      std::string rel_ = relationText(speaker, about), t; bool kin = rel_ == "wife" || rel_ == "husband" || rel_ == "sister" || rel_ == "brother" || rel_ == "mother" || rel_ == "father" || rel_ == "son" || rel_ == "daughter" || rel_ == "cousin";
      if (!q.alive) return kin ? "My " + rel_ + ". I miss " + (q.female ? "her" : "him") + " every day." : q.given + "'s gone now. " + (o->affection > 20 ? "One of the good ones." : "I won't speak ill of the dead.");
      if (!kin && a >= 14 && o->affection < 20) if (const Past* g = grudgeStory(p, q)) { const Teller tl = teller(p); return "A " + q.family + ". " + past_->tell(*g, &tl) + ". I don't forget it just because I wasn't born."; }
      if (kin) t = "That's my " + rel_ + ". ";
      if (o->affection > 60) t += s.pick({"There's nobody I'd rather have beside me.", "I'd trust them with my life."}); else if (o->affection > 28) t += s.pick({"Good company. I like them.", "Always been decent to me."}); else if (o->affection > -15) t += s.pick({"We nod in the street.", "Nothing to say against them."}); else if (o->affection > -45) t += s.pick({"We don't get on.", "I keep my distance."}); else t += s.pick({"I can't bear the sight of them.", "Don't say that name near me."});
      if (o->familiarity > 30 && o->affection > -15 && s.pick({"y", ""})[0]) if (const std::string h = quirk(q, about % 2); !h.empty()) t += " " + h + ", that one.";
      for (const Memory& k : p.memories) { const Event* e = findEvent(k.event); if (e && (k.blamed == about || e->b == about) && impactOf(e->kind).gravity > 0.28f) { t += " " + describe(*e, k.blamed, speaker) + "."; break; } }
      if (p.trait[Honesty] > -0.2f && o->debt > 0) t += " I owe them " + coins(o->debt) + ", as it happens.";
      return t;
    }
    case Topic::Town: {
      if (p.visitor) return name_ + "? " + (kind_ == SiteKind::City ? s.pick({"Too many people, all of them in a hurry.", "I get lost every time. I'd never say so at home."}) : kind_ == SiteKind::Village ? s.pick({"Quiet. You can hear yourself think.", "Small, but they feed you well."}) : s.pick({"It's a decent place. They keep the road mended.", "I like it well enough."})) + " I'll be glad to see " + siteName(p.livesIn) + " again, though.";
      std::string t = name_ + (p.trait[Openness] > 0.3f ? (kind_ == SiteKind::City ? "? You'll never see all of it. I haven't. " : "? It's small. But it's ours. ") : " suits me. ");
      for (const lore::NamedTown& n : lore::kTown) if (name_ == n.name && p.id % 2 == 0) t = std::string(n.habit) + " ";
      if (mayor_ == speaker) t += kind_ == SiteKind::Village ? "They call me elder here, so be kind." : "And I'm its mayor, so be kind."; else if (mayor_ >= 0) { const Rel* m = findRel(speaker, mayor_); t += (kind_ == SiteKind::Village ? "The elder's " : "The mayor's ") + fullName(mayor_) + (m && m->respect > 15 ? ", and does it well. " : m && m->respect < -15 ? ", more's the pity. " : ". "); }
      if (price_[static_cast<int>(Good::Bread)] > goodInfo(Good::Bread).base * 1.3f) t += "Bread costs too much, everyone will tell you that.";
      else if (weather_.rain > 0.3f) t += "It isn't always this wet.";
      return t;
    }
    default: return cold ? "Good." : r.affection > 30 ? (p.id % 3 == 0 ? std::string(lore::godName(shownGod(p))) + " keep you." : cultureOf(p.folk) != Culture::Bretonnia ? std::string(waysOf(cultureOf(p.folk)).bye) : s.pick({"Keep your lamp lit.", "Come and find me again.", "Don't be a stranger."})) : s.pick({"Good road.", "Right, then.", "Keep your lamp lit."});
  }
}

}  // namespace hz
