// Nine ways for a life in the Vale to have been going before anybody was playing it. Each one is made of things the
// world already has: a mother and father who remember it, a debt, a dog, an empty house, a hand painted on a door.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
struct Words { const char *name, *text, *odd; };
const Words kOrigins[] = {
  {"Off the cart", "You know nobody, and nobody knows you. You have a bag, some savings and the whole Vale in front of you.",
   "The carter says you talked in your sleep, all the way from the last inn. It wasn't any language they knew. They say it sounded like half of a conversation."},
  {"Born here", "You grew up in this town. Your family is here, and so is somebody you have known since you were five, and somebody you have disliked for just as long.",
   "When you were seven, the temple bell rang in the middle of the night with nobody near it. You told everybody. They all say you dreamed it, and they all say it too quickly."},
  {"The last of an old name", "Your family mattered once. What is left is a big cold house, a name that people remember for different reasons, and you.",
   "Behind a loose stone by the hearth there is one page in a language nobody knows. You have looked at it since you were small. Some evenings you almost understand the second line."},
  {"Apprentice", "You have a trade, a place to do it, and somebody good to learn it from, who has never once said so.",
   "You made something in your sleep, once. You woke at the bench with your hands sore, and there it was: a small pale disc with a crack across it, better than anything you can make awake."},
  {"Out of the woods", "You were raised a long way from any road. You know animals better than people, and one of them came with you.",
   "There is a clearing where no bird sings and no snow lies. You slept there once, when you were lost, and in the morning you knew the way home."},
  {"Home from the wars", "You took the Empire's coin and did what you were told for six years. You came back. Most of your friends didn't.",
   "You were hit by an arrow at a river crossing. You remember it going in. When you looked there was no wound, only a mark like a crack in a plate, and it aches before the bells ring."},
  {"Running from something", "You used to do a little work for the Black Hand. You left in the night with a bag of their money. They can count.",
   "There was something else in the bag: a coin with no face on either side. You have spent it twice. It is in your pocket."},
  {"Left at the temple", "Somebody put you on the temple steps in a basket. The temple taught you to read, to mend people, and to get up too early.",
   "You have prayed every day of your life, and nobody has ever answered. Once, in the winter you turned twelve, somebody breathed in, as if they were about to."},
  {"A full house", "You are married, there are two children, and the roof is yours. There is never quite enough of anything, except noise.",
   "Your youngest talks to somebody in the corner by the stove. Children do. But last week you both stopped to listen, and the child waited, and nodded, and said: \"They can hear you too.\""},
};
static_assert(sizeof(kOrigins) / sizeof(kOrigins[0]) == static_cast<size_t>(Origin::Count));
const char* const kFrom[] = {  // what somebody of each land has left behind them
  "", "You still listen for the sea under the ice. ", "You keep looking for the sun on something gold. ", "You have sand in your bag from a harbour three weeks away. ", "You had forgotten that the air could smell of nothing. ",
  "The trees here are very small. You are trying not to say so. ", "You have never seen so many people who eat without pepper. ", "There is far too much sky. ", "It is so dry here that your skin feels borrowed. ", "Nothing here chimes when the wind blows. You hadn't known you would miss that. "};
bool letters(const std::string& s) { for (char c : s) if (static_cast<unsigned char>(c) < 32 || c == '"' || c == '<' || c == '&' || c == '\\') return false; return s.size() <= 24; }
}  // namespace

const char* originName(Origin o) { return o < Origin::Count ? kOrigins[static_cast<size_t>(o)].name : "Nobody knows"; }
const char* originText(Origin o) { return o < Origin::Count ? kOrigins[static_cast<size_t>(o)].text : ""; }

std::string Region::beginRefusal(const Start& s) const {
  if (s.origin >= Origin::Count || s.folk >= Folk::Count || s.town < 0 || s.town >= size()) return "There is no such person.";
  if (life_->origin != Origin::Count || !life_->line.empty()) return "You have begun already.";
  if (s.age < 16 || s.age > 70) return "Choose an age from 16 to 70.";
  if (!letters(s.given) || !letters(s.family)) return "Nobody could spell that.";
  if (player_ >= 0) {
    if (outside_ || depths_->inside >= 0 || wilds_->facing >= 0) return "You are in the middle of something.";
    for (const auto& t : towns_) if (t->player_ >= 0) { const Person& p = t->P(t->player_); if (p.business >= 0 || p.partner >= 0 || p.faction >= 0 || !p.children.empty() || t->playerHome() >= 0) return "You have begun already."; }
  }
  const Town& c = town(s.town); if (c.stats().population < 20) return "There is hardly anybody in " + c.name_ + ".";
  if (s.origin == Origin::Household && s.age < 21) return "You would have to be at least 21.";
  if (s.origin == Origin::Soldier && s.age < 22) return "You would have to be at least 22. You were away for six years.";
  if (s.origin == Origin::Apprentice && s.age > 30) return "You would have to be 30 or younger.";
  if (s.origin == Origin::LastName && !bretonnian(s.folk)) return "The old families of the Vale are human and half-elven.";
  if (s.origin == Origin::Novice && c.findPlace(PlaceKind::Temple, None) < 0) return "There is no temple in " + c.name_ + ".";
  if ((s.origin == Origin::Household || s.origin == Origin::LastName) && c.findHome(4) < 0) return "No house stands empty in " + c.name_ + ". Choose another town.";
  if (s.origin == Origin::Apprentice) {
    bool any = false; for (const Business& b : c.businesses_) any = any || (b.open && !b.civic && b.owner >= 0 && c.resident(c.P(b.owner)) && c.age(c.P(b.owner)) >= 18 && (s.trade >= static_cast<BizKind>(kBizKinds) || b.kind == s.trade));
    if (!any) return "Nobody in " + c.name_ + " could teach you that.";
  }
  return "";
}

DeedResult Region::begin(const Start& s) {
  sync(); if (const std::string no = beginRefusal(s); !no.empty()) return {false, no};
  const bool fresh = player_ < 0; Rng d(mix64(mix64(static_cast<uint64_t>(now_) ^ life_->dice) + static_cast<uint64_t>(s.origin) * 977u + static_cast<uint64_t>(s.town) * 31u));
  Town& c = at(s.town); const int today = c.today();
  if (fresh) { player_ = s.town; c.addPlayer("", "", true); }
  else if (player_ != s.town) { const bool put = at(player_).placed_; leaveTown(); enterTown(s.town); c.placed_ = put; }
  const Id me = c.player_; const bool put = c.placed_;

  // Nobody below may keep a reference to a person across newPerson(), which is why everything goes by id.
  const auto bond = [&](Id a, Id b, float like, float trust, float known) { Rel& r = c.rel(a, b); r.affection = clampf(like, -100, 100); r.trust = clampf(trust, -100, 100); r.respect = clampf(like * 0.4f, -100, 100); r.familiarity = clampf(known, 0, 100); r.lastMetDay = today - 1; };
  const auto both = [&](Id a, Id b, float like, float trust, float known) { bond(a, b, like, trust, known); bond(b, a, like, trust, known); };
  const auto somebody = [&](int lo, int hi, const std::vector<Id>& but) {  // a resident of about that age
    std::vector<Id> l; for (const Person& p : c.people_) if (c.resident(p) && p.household >= 0 && p.jailUntilDay <= today && c.age(p) >= lo && c.age(p) <= hi && std::find(but.begin(), but.end(), p.id) == but.end()) l.push_back(p.id);
    return l.empty() ? None : l[ix(d.below(static_cast<int>(l.size())))]; };
  const auto neighbours = [&](int n, float like, float known) {  // people who have seen them about for years
    std::vector<Id> l; for (const Person& p : c.people_) if (c.resident(p) && c.age(p) >= 8 && !c.findRel(p.id, me)) l.push_back(p.id);
    for (; n > 0 && !l.empty(); --n) { const size_t k = ix(d.below(static_cast<int>(l.size()))); const float v = like + d.bell() * 14; both(l[k], me, v, v * 0.7f, known + d.range(0, 20)); l[k] = l.back(); l.pop_back(); } };
  const auto rent = [&] { const Id h = c.findHome(1); if (h < 0) return false; Household& q = c.houseOf(c.P(me)); q.home = h; c.L(h).household = q.id; c.hearth_ = {}; c.hearth_.rentDue = today + 14; return true; };
  const auto own = [&](int room) { const Id h = c.findHome(room); Household& q = c.houseOf(c.P(me)); q.home = h; c.L(h).household = q.id; c.hearth_ = {}; c.hearth_.bought = true; return h; };
  const auto make = [&](Form f, std::vector<Part> parts, float work, const char* name) { Thing t; t.form = f; t.parts = std::move(parts); t.work = work; t.edge = f == Form::Bow ? 0.0f : 0.65f; t.temper = 0.6f; t.hafted = t.strung = true; t.made = today - 900; t.name = name; t.id = craft_->next++; craft_->things.push_back(std::move(t)); return craft_->things.back().id; };

  const auto raised = [&](Id i, Folk f, float skill) { for (BizKind k : folkInfo(f).craft) if (static_cast<int>(k) < kBizKinds) c.P(i).skill[static_cast<int>(k)] = skill; };  // some peoples have no trade of their own
  Person& p0 = c.P(me); p0.female = s.female; p0.folk = s.folk; p0.birthDay = today - daysLivedAt(s.folk, s.age) - d.below(kDaysPerYear / 2); p0.rels.clear(); p0.hair = static_cast<uint8_t>(d.below(6));
  std::string given = s.given, family = s.family; if (given.empty()) given = folkGiven(s.folk, s.female, d); if (family.empty()) family = bretonnian(s.folk) ? familyName(d.below(kHouses)) : s.folk == Folk::Orc ? orcName(folkFamily(s.folk, d), s.female) : folkFamily(s.folk, d);
  int house = familyIndex(family), forebear = -1; float coin = 120; Id tie = None; std::string t; const std::string& tn = c.name_; const int m = static_cast<int>(now_ % kDay); const bool dark = m < 6 * 60 || m > 19 * 60;
  const char* const time = dark ? "It is dark" : m < 12 * 60 ? "It is morning" : "It is afternoon";

  switch (s.origin) {
    case Origin::Native: {
      Id mum = None, dad = None; float top = -1;
      for (const Person& p : c.people_) {  // whoever could have had them, and when
        if (!c.resident(p) || !p.female || p.partner < 0 || p.bond != Bond::Married || p.household < 0) continue;
        const Person& q = c.P(p.partner); if (!c.resident(q) || q.female || q.household != p.household || !couldBeParent(p.folk, s.folk) || !couldBeParent(q.folk, s.folk)) continue;
        const int then = bodyAge(p.folk, p0.birthDay - p.birthDay), his = bodyAge(q.folk, p0.birthDay - q.birthDay); if (p0.birthDay <= p.birthDay || p0.birthDay <= q.birthDay || then < 18 || then > 43 || his < 18 || his > 58) continue;
        bool near = false; for (Id k : p.children) near = near || std::abs(c.P(k).birthDay - p0.birthDay) < 300; if (near) continue;
        const float v = d.unit() + (p.children.empty() ? 0.0f : 0.4f); if (v > top) { top = v; mum = p.id; dad = q.id; } }
      if (mum >= 0) {
        if (s.family.empty()) family = s.folk == Folk::Orc ? c.P(mum).given + (s.female ? "sdaughter" : "son") : folkInfo(s.folk).shares ? c.P(dad).family : family;
        house = familyIndex(family); const std::vector<Id> kin = c.P(mum).children; c.P(me).mother = mum; c.P(me).father = dad; c.P(mum).children.push_back(me); c.P(dad).children.push_back(me);
        for (Id q : {mum, dad}) { bond(q, me, 74 + d.bell() * 10, 66, 96); bond(me, q, 66, 70, 96); }
        int sibs = 0; std::string sib; for (Id k : kin) if (c.P(k).alive) { both(k, me, 44 + d.bell() * 24, 45, 92); if (c.P(k).inTown) { ++sibs; sib = c.P(k).given; } }
        tie = mum; t = "You have known every stone of " + tn + " since before you could say so. " + c.P(mum).given + " and " + c.P(dad).given + (sibs ? " raised you, along with " + (sibs == 1 ? sib : std::to_string(sibs) + " others") + "." : " raised you, and had nobody else to practise on.");
      } else { tie = somebody(40, 75, {}); if (tie >= 0) { both(tie, me, 64, 66, 90); t = "You have known every stone of " + tn + " since before you could say so. Your parents are in the graveyard, and it was " + c.fullName(tie) + " who made sure you had shoes."; } }
      const int a = s.age; const Id pal = somebody(std::max(14, a - 4), a + 5, {mum, dad, tie}); if (pal >= 0 && !c.findRel(pal, me)) { both(pal, me, 66, 70, 88); t += " " + c.P(pal).given + " has been your best friend since you were both five."; }
      const Id foe = somebody(std::max(14, a - 6), a + 8, {mum, dad, tie, pal}); if (foe >= 0 && !c.findRel(foe, me)) { both(foe, me, -36, -25, 80); t += " " + c.P(foe).given + " has not liked you since about a week after that."; }
      neighbours(static_cast<int>(70 * c.scale_), 12, 36); coin = 90; t += rent() ? " This is your first place of your own. You can hear everybody you know from the window." : " There isn't an empty room in town, so you sleep where you can until there is.";
      raised(me, s.folk, 14);
      break; }
    case Origin::LastName: {
      std::vector<int> gone; for (size_t i = 0; i < history_->houses.size(); ++i) if (const House& q = history_->houses[i]; q.gone > 0 && q.name != "Valcourt" && q.name != "Ysmere") gone.push_back(static_cast<int>(i));
      if (!gone.empty() && s.family.empty()) { house = gone[ix(d.below(static_cast<int>(gone.size())))]; family = history_->houses[ix(house)].name; }
      if (house >= 0) { const int year = p0.birthDay / kDaysPerYear; forebear = history_->parentFor(d, house, s.town, year, -1); }
      const Id home = own(6); c.L(home).damage = std::min(0.3f, c.L(home).damage + 0.22f); coin = 14; c.P(me).skill[static_cast<int>(BizKind::School)] = 25;
      for (const Person& p : c.people_) { if (!c.resident(p) || c.age(p) < 30 || d.chance(0.75f)) continue; const float g = history_->grudge(house, p.house); const float v = g > 25 ? -20 - g * 0.15f : d.range(-6, 16); bond(p.id, me, v, v * 0.5f, 22); bond(me, p.id, v * 0.4f, v * 0.3f, 22); }
      tie = somebody(58, 90, {}); if (tie >= 0) both(tie, me, 58, 62, 80);
      t = "The house has " + std::to_string(4 + d.below(5)) + " rooms, and you live in one of them, because that is the one with the fire. There was a " + family + " in " + tn + " before there was a wall. Now there is you." + (tie >= 0 ? " Old " + c.P(tie).given + " used to work for your grandmother, and still brings you soup, and still uses the back door." : "") + " You have fourteen coins, and the rain is coming in on the stairs."; break; }
    case Origin::Apprentice: {
      Id shop = None; float top = -99; for (const Business& b : c.businesses_) { if (!b.open || b.civic || b.owner < 0 || !c.resident(c.P(b.owner)) || c.age(c.P(b.owner)) < 18 || (s.trade < static_cast<BizKind>(kBizKinds) && b.kind != s.trade)) continue; const float v = d.unit() * 2 + (static_cast<int>(b.staff.size()) < b.slots ? 1.0f : -1.0f) + c.P(b.owner).trait[Kindness] * 0.4f + c.P(b.owner).skill[static_cast<int>(b.kind)] * 0.01f; if (v > top) { top = v; shop = b.id; } }
      tie = c.B(shop).owner; const BizKind k = c.B(shop).kind; both(tie, me, 40, 52, 84); c.hire(me, shop); c.P(me).jobDay = today - 400; c.P(me).skill[static_cast<int>(k)] = 42;
      for (Id q : c.B(shop).staff) if (q != me && q != tie) both(q, me, 24 + d.bell() * 16, 24, 70);
      for (Id q : c.houseOf(c.P(tie)).members) if (q != tie && !c.findRel(q, me)) both(q, me, 22 + d.bell() * 16, 22, 60);
      neighbours(static_cast<int>(26 * c.scale_), 8, 26); coin = 60; const bool roof = rent(); const std::string n = c.P(tie).given;
      t = "You swept the floor at " + c.B(shop).name + " for a year before " + n + " let you touch anything. That was four years ago. Now " + n + " only looks over your shoulder on difficult days." + (roof ? " You have a room, a bed that is almost long enough, and work in the morning." : " You sleep behind the shop, and you have work in the morning."); break; }
    case Origin::Woods: {
      coin = 22; rent(); c.P(me).trait[Courage] = 0.35f; c.P(me).skill[static_cast<int>(BizKind::Woodcutter)] = 30; wilds_->craft = std::max(wilds_->craft, 38.0f); craft_->forage = std::max(craft_->forage, 40.0f); magic_->known[static_cast<size_t>(School::Grow)] = std::max(magic_->known[static_cast<size_t>(School::Grow)], 12.0f);
      craft_->wield = make(Form::Bow, {{Stuff::Yew, 1}}, 0.6f, ""); const std::string dog = companion(s.town, d.between(600, 1400)); for (Landmark& l : sights_->list) if (std::abs(l.x - sites_[ix(s.town)].x) + std::abs(l.y - sites_[ix(s.town)].y) < 9) l.seen = 1;
      tie = somebody(25, 70, {}); if (tie >= 0) both(tie, me, 18, 30, 34);
      t = "You walked for three days to get here, and you heard " + tn + " an hour before you saw it. People stand too close and ask you things. " + dog + " doesn't like it either, and is leaning on your leg." + (tie >= 0 ? " You know one person: " + c.fullName(tie) + " buys your furs, and once gave you an orange." : "") + " You have a bow, and you have never needed anybody to tell you which way was north."; break; }
    case Origin::Soldier: {
      coin = 95; c.P(me).trait[Courage] = 0.6f; c.P(me).build = 3; c.P(me).skill[static_cast<int>(BizKind::Watch)] = 45; craft_->wield = make(Form::Sword, {{Stuff::IronOre, 0.97f}, {Stuff::Charcoal, 0.03f}}, 0.55f, "the Empire's sword"); { Thing q; q.form = Form::Cloak; q.parts = {{Stuff::Wool, 1}}; q.work = 0.3f; q.made = today - 1500; q.tint = 0x7a2f2a; q.name = "a soldier's cloak"; q.id = craft_->next++; craft_->things.push_back(std::move(q)); craft_->wear = craft_->things.back().id; }
      tie = somebody(std::max(20, s.age - 8), s.age + 10, {}); if (tie >= 0) { both(tie, me, 62, 84, 72); c.P(tie).trait[Courage] = std::max(c.P(tie).trait[Courage], 0.3f); }
      const Id late = somebody(40, 72, {tie}); if (late >= 0) both(late, me, -8, 20, 30);
      neighbours(static_cast<int>(16 * c.scale_), 4, 16); const bool roof = rent();
      t = "They gave you ninety-five coins and a cloak, and told you the war was over, which was news to the war. " + tn + " is smaller than you remember." + (tie >= 0 ? " " + c.P(tie).given + " carried you two miles, once, and is the only person here who knows when not to talk." : "") + (late >= 0 ? " " + c.P(late).given + " keeps looking at you in the street. You served with their nephew. They haven't asked yet." : "") + (roof ? " You have a room. You sleep facing the door." : ""); break; }
    case Origin::Runaway: {
      coin = 230; float& hand = guilds_->standing[static_cast<size_t>(Hand::Black)]; hand = std::min(hand, -55.0f); c.P(me).trait[Courage] = 0.2f; craft_->wield = make(Form::Knife, {{Stuff::IronOre, 1}}, 0.5f, "");
      guilds_->notes.push_back({today, "You left the Black Hand in the night, with two hundred and thirty coins that were theirs. They will find you sooner or later. Be awake when they do."});
      for (const HandMember& q : guilds_->members) if (q.hand == Hand::Black && homeOf(q.soul) == s.town) { const Id i = c.localOf(q.soul); if (i >= 0 && c.P(i).alive) bond(i, me, -30, -60, 10); }
      tie = somebody(20, 60, {}); if (tie >= 0) { bond(tie, me, 26, 20, 18); bond(me, tie, 20, 10, 18); } rent();
      t = "You chose " + tn + " because you had never once mentioned it to anybody. " + time + ". You have a knife, a name that is nearly yours, and two hundred and thirty coins that belong to the Black Hand." + (tie >= 0 ? " " + c.fullName(tie) + " let you ride in on the back of a cart and didn't ask why you were lying down." : "") + " Lock your door. Make some friends. Get better at listening."; break; }
    case Origin::Novice: {
      coin = 20; float* k = magic_->known; k[static_cast<size_t>(School::Mend)] = std::max(k[static_cast<size_t>(School::Mend)], 34.0f); k[static_cast<size_t>(School::Ward)] = std::max(k[static_cast<size_t>(School::Ward)], 12.0f); c.P(me).skill[static_cast<int>(BizKind::Temple)] = 40; c.P(me).god = static_cast<uint8_t>(c.patron()); magic_->blessed = std::max(magic_->blessed, today + 20);
      const Id temple = c.findPlace(PlaceKind::Temple, None); const Id b = c.L(temple).business; if (b >= 0) { for (Id q : c.B(b).staff) if (q != me) { both(q, me, 46 + d.bell() * 14, 58, 92); if (tie < 0 || c.age(c.P(q)) > c.age(c.P(tie))) tie = q; } }
      if (tie < 0) { tie = somebody(50, 90, {}); if (tie >= 0) both(tie, me, 55, 62, 90); } neighbours(static_cast<int>(50 * c.scale_), 14, 34); const bool roof = rent();
      t = std::string("You were found on the steps of ") + (c.L(temple).name.rfind("Temple", 0) == 0 ? "the " : "") + c.L(temple).name + " in a basket, with a very bad cold." + (tie >= 0 ? " " + c.fullName(tie) + " has been pretending for years that it was no trouble." : "") + " You can read, you can mend a cut without leaving a mark, and you know everybody's funeral by heart. This spring they told you, kindly, that you should see what the rest of it is like." + (roof ? " So you have a room in the town. It is very quiet. Nobody rings anything." : ""); break; }
    case Origin::Household: {
      const Id home = own(6); coin = 130; const Folk kind = bretonnian(s.folk) ? (d.chance(0.7f) ? s.folk : s.folk == Folk::Human ? Folk::HalfElf : Folk::Human) : s.folk; const int their = clampi(s.age + d.between(-4, 4), 20, 64); const int born = today - daysLivedAt(kind, their) - d.below(kDaysPerYear / 2);
      const std::string maiden = bretonnian(kind) ? familyName(d.below(kHouses)) : folkFamily(kind, d); const Id mate = c.newPerson(s.loves, born, maiden, kind).id; tie = mate;
      { Person& q = c.P(mate); if (bretonnian(kind) && bretonnian(s.folk)) { q.family = family; q.house = static_cast<int16_t>(house); } (s.female ? q.likesWomen : q.likesMen) = true; q.trait[Kindness] = std::max(q.trait[Kindness], 0.1f); q.partner = me; q.bond = Bond::Married; q.bondDay = today - 7 * kDaysPerYear; }
      raised(mate, kind, 40);
      { Person& q = c.P(me); q.partner = mate; q.bond = Bond::Married; q.bondDay = today - 7 * kDaysPerYear; (s.loves ? q.likesWomen : q.likesMen) = true; } std::vector<Id> all{mate}; const bool blood = s.female != s.loves; const int span = std::max(2, std::min(s.age, their) - 18);
      for (int i = 0; i < 2; ++i) {
        const Id mum = s.female ? me : mate, dad = mum == me ? mate : me; const Folk kf = blood ? childFolk(c.P(mum).folk, c.P(dad).folk, d) : s.folk; const bool girl = d.chance(0.5f); const int years = i ? std::min(3, span - 1) : std::min(7, span); const std::string fam = bretonnian(kf) && bretonnian(s.folk) ? family : c.childFamily(kf, girl, c.P(mum), &c.P(dad));
        const Id kid = c.newPerson(girl, today - years * kDaysPerYear - d.below(200), fam, kf).id; Person& q = c.P(kid); q.mother = mum; q.father = dad; c.inheritTraits(q, &c.P(mum), &c.P(dad)); c.P(me).children.push_back(kid); c.P(mate).children.push_back(kid); all.push_back(kid); }
      for (Id q : all) { c.joinHousehold(q, c.P(me).household); c.chooseDream(c.P(q)); Person& w = c.P(q); w.act = {}; w.act.kind = Act::Idle; w.act.place = home; c.L(home).occupants.push_back(q); w.settledT = w.departT = w.arriveT = now_; c.scheduleWake(w, now_ + 5 + d.below(20)); }
      for (Id a : all) { both(a, me, a == mate ? 72.0f : 80.0f, 76, 96); for (Id b : all) if (a != b) bond(a, b, 66, 62, 94); } neighbours(static_cast<int>(40 * c.scale_), 10, 30);
      raised(me, s.folk, 30);
      c.houseOf(c.P(me)).pantry[static_cast<int>(Good::Flour)] += 12; c.houseOf(c.P(me)).pantry[static_cast<int>(Good::Vegetables)] += 10;
      t = c.P(mate).given + " was up before you, and has already had the argument about shoes. " + c.P(all[1]).given + " says it was " + c.P(all[2]).given + ". " + c.P(all[2]).given + " says nothing, with great dignity, and is holding the spoon. The house is yours, all of it, including the part that leaks. There are a hundred and thirty coins in the jar, and nobody in this room has found work yet."; break; }
    default: {
      coin = 120; const Culture from = cultureOf(s.folk); t = time + std::string(", and the cart has stopped on the last hill. ") + (dark ? "Below you the valley is a few lamps and a great deal of mist" : "Below you the valley is full of mist") + ", with one tower standing out of it. \"That's " + tn + ",\" says the carter. \"You get used to it.\" " + kFrom[static_cast<size_t>(from)] + "You have a bag, a hundred and twenty coins, and nobody in the whole Vale who knows your name."; break; }
  }

  for (auto& w : towns_) if (w->player_ >= 0) { Person& p = w->P(w->player_); const Person& q = c.P(me); p.given = given; p.family = p.born = family; p.house = static_cast<int16_t>(house); p.forebear = forebear; p.female = s.female; p.folk = s.folk; p.birthDay = q.birthDay; p.hair = q.hair; p.build = q.build; for (int i = 0; i < TraitCount; ++i) p.trait[i] = q.trait[i]; for (int i = 0; i < kBizKinds; ++i) p.skill[i] = q.skill[i]; if (w.get() != &c && p.household >= 0) w->houseOf(p).coin = 0; }
  c.houseOf(c.P(me)).coin = coin;
  life_->origin = s.origin; life_->began = today; life_->where = s.town; life_->tie = tie >= 0 ? c.P(tie).soul : -1; life_->opening = t; life_->odd = kOrigins[static_cast<size_t>(s.origin)].odd;
  const Id home = c.playerHome(), at_ = s.origin == Origin::Cart || s.origin == Origin::Woods || home < 0 ? c.findPlace(PlaceKind::Gate, None) : home;
  if (!put && at_ >= 0) { Person& p = c.P(me); std::vector<Id>& o = c.L(p.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me), o.end()); p.act.place = at_; c.L(at_).occupants.push_back(me); p.from = None; p.departT = p.arriveT = p.settledT = now_; }
  if (s.origin == Origin::Cart || s.origin == Origin::Woods || s.origin == Origin::Runaway) { if (fresh) c.noteLife(me, c.happen(Ev::Arrived, me, None, c.findPlace(PlaceKind::Gate, None), 0, 1)); } else if (s.origin == Origin::Soldier) c.witness(c.happen(Ev::HomeFromWar, me, None, c.findPlace(PlaceKind::Gate, None), 0, 1), c.findPlace(PlaceKind::Gate, None));
  return {true, t};
}

// For the first half year or so, now and then, how somebody got here is the first thing people think of.
std::string Town::originTalk(const Person& p) const {
  if (!life_ || player_ < 0 || life_->origin >= Origin::Count || !life_->line.empty() || life_->where != index_ || today() - life_->began > 160 || p.visitor || p.player || ageOn(p, today()) < 14 || p.act.kind == Act::Jail) return "";
  const Rel* r = findRel(p.id, player_); const float like = r ? r->affection : 0, known = r ? r->familiarity : 0; const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 53u + static_cast<uint64_t>(today()) * 7u); const Person& me = P(player_); const std::string& n = me.given;
  if (p.soul == life_->tie && h % 2 == 0) switch (life_->origin) {
    case Origin::Native: return me.mother == p.id || me.father == p.id ? (h >> 8) % 2 ? "There you are. You're thin. Are you eating? You're not eating." : "You could come round without needing something, you know. What do you need?" : "I still look at your shoes first. I can't help it.";
    case Origin::LastName: return "Your grandmother would have had that roof mended by now. I'm only saying. There's soup.";
    case Origin::Apprentice: return (h >> 8) % 2 ? "You're late. You're not, I know you're not. I just like to say it." : "Show me your hands. Good. That's what they should look like.";
    case Origin::Woods: return "You came in by the gate this time. That's good. People like it when you use the gate.";
    case Origin::Soldier: return "Did you sleep? No. Me neither. Sit down, then.";
    case Origin::Runaway: return "I never asked, and I'm not asking now. But there was somebody by the gate this morning who did.";
    case Origin::Novice: return "You still wake up before the bell, don't you? So do I. It's a curse.";
    default: return "";
  }
  if (h % 5 != 0 || like > 45) return "";
  switch (life_->origin) {
    case Origin::Cart: return known > 30 ? "" : (h >> 8) % 2 ? "You're the one who came on the cart. People said you were taller." : "Still here? Most of the ones off the cart are gone by the second week. Good for you.";
    case Origin::Native: return known < 20 ? "" : like < -10 ? "I remember you when you were six. You haven't improved." : (h >> 8) % 2 ? n + "! I remember when you fell in the trough. I tell everybody." : "You've your " + std::string(me.mother >= 0 ? "mother" : "family") + "'s way of standing. Has anybody told you?";
    case Origin::LastName: return like < -10 ? "A " + me.family + ". I thought we'd finished with those." : (h >> 8) % 2 ? "You're never a " + me.family + ". I thought there weren't any left." : "My grandfather used to take his hat off to that house. I don't know that I'm going to.";
    case Origin::Apprentice: if (const Id t = localOf(life_->tie); t >= 0 && known > 15) return (h >> 8) % 2 ? "You're " + P(t).given + "'s apprentice. Is it true about the shouting?" : P(t).given + " says you're getting good. Don't say I told you."; return "";
    case Origin::Woods: return (h >> 8) % 2 ? "You're the one from the forest. Is it true you can hear a hare breathing?" : "You don't have to stand with your back to the wall, you know. Nobody's going to eat you.";
    case Origin::Soldier: return like < -4 && known > 20 ? "You were with my nephew. At the end. I'm not ready to ask. I just wanted you to know I'm going to." : (h >> 8) % 2 ? "Six years, was it? You'll find nothing's changed. That's not a good thing." : "My cousin went with the Empire. I keep the chair by the stove for them.";
    case Origin::Runaway: return (h >> 8) % 2 ? "You looked behind you twice just now. I'm not asking. I'm saying other people can see it too." : "New, aren't you? You've a good coat for somebody with no work.";
    case Origin::Novice: return (h >> 8) % 2 ? "You're the temple's foundling! You held my hand when we buried Dad. I've not forgotten." : "Out of the temple at last? They'll miss you at the bell.";
    case Origin::Household: return (h >> 8) % 2 ? "Yours are the two who were on my roof. They were very polite about it." : "You've your hands full. I don't mean that badly. I've had three.";
    default: return "";
  }
}

}  // namespace hz
