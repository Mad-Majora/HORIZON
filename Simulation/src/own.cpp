// What it takes to stop being a traveller: somewhere to sleep, something to do, somebody to
// come home to, and a name that is still in use when you are gone.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string coinText(float v) { const int n = static_cast<int>(v + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string lowerName(const char* s) { std::string t = s; if (!t.empty() && t[0] >= 'A' && t[0] <= 'Z') t[0] = static_cast<char>(t[0] + 32); return t; }
}  // namespace

// ---------------------------------------------------------------- a home

float Town::homePrice(Id place) const { const Place& p = L(place); const float size = static_cast<float>(p.tw * p.th); return std::round((60 + size * 11) * (0.6f + 0.4f * p.grade) * (kind_ == SiteKind::City ? 1.5f : kind_ == SiteKind::Town ? 1.15f : 0.8f)); }
float Town::homeRent(Id place) const { return std::max(5.0f, std::round(homePrice(place) * 0.035f)); }  // a week
Id Town::playerHome() const { return player_ >= 0 && P(player_).household >= 0 ? houseOf(P(player_)).home : None; }
std::string Town::whyNoHome(Id place, bool buy) const {
  if (player_ < 0 || place < 0 || place >= static_cast<Id>(places_.size())) return "There is nothing there.";
  const Place& p = L(place); const Person& me = P(player_); const Household& h = houseOf(me);
  if (p.kind != PlaceKind::House) return "Nobody lives there.";
  if (!me.inTown || me.away) return "You are not in " + name_ + ".";
  if (h.home == place) return buy && hearth_.bought ? "It is already yours." : buy && h.coin < homePrice(place) ? "It costs " + coinText(homePrice(place)) + "." : buy ? "" : "You live here.";
  if (p.household >= 0) return "Somebody lives there.";
  if (!p.usable()) return "Nobody could live there as it is.";
  if (outcast()) return "Nobody here will sell or let to you.";
  if (!buy && h.members.size() > 1) return "There are too many of you to be lodgers. You would have to buy it.";
  if (p.yours) return "";
  const float need = buy ? homePrice(place) : homeRent(place) * 2; return h.coin < need ? (buy ? "It costs " : "They want two weeks in advance, which is ") + coinText(need) + "." : "";
}
DeedResult Town::takeHome(Id place, bool buy) {
  if (const std::string no = whyNoHome(place, buy); !no.empty()) return {false, no};
  Household& h = houseOf(P(player_)); const bool made = L(place).yours; buy = buy || made; const float cost = made ? 0.0f : buy ? homePrice(place) : homeRent(place) * 2; h.coin -= cost; treasury_ += cost; const bool same = h.home == place;
  if (!same) { if (h.home >= 0 && L(h.home).household == h.id) L(h.home).household = None; h.home = place; L(place).household = h.id; }
  hearth_.bought = buy; hearth_.missed = 0; hearth_.rentDue = today() + 14; if (!placed_) goTo(place);
  if (!same) { const int32_t e = happen(Ev::Settled, player_, None, place, buy ? 1 : 0, 1); noteLife(player_, e); for (Id i : L(place).occupants) if (i != player_) learn(P(i), e, player_, None, 0, 0.8f); }
  return {true, same ? "You count it out on the table, and the house is yours. Nobody can ask you to leave it." : buy ? "The key is heavier than you expected. You walk through every room twice. It is yours." : "It is not much, and it is not yours, but the door locks from the inside."};
}
DeedResult Town::leaveHome() {
  if (playerHome() < 0) return {false, "You have no home to leave."};
  Household& h = houseOf(P(player_)); if (h.members.size() > 1) return {false, "Your family lives there."};
  const float back = hearth_.bought && L(h.home).damage < 0.5f ? homePrice(h.home) * 0.7f : 0.0f; h.coin += back; treasury_ -= back; if (hearth_.bought) L(h.home).yours = false; if (L(h.home).household == h.id) L(h.home).household = None; h.home = None; hearth_.bought = false; hearth_.missed = 0;
  return {true, back > 0 ? "You sell it for " + coinText(back) + ", which is less than it was worth to you." : "You leave the key on the table."};
}
DeedResult Town::sleepAtHome() {
  const Id home = playerHome(); if (home < 0) return {false, "You have nowhere of your own to sleep."}; if (!L(home).usable()) return {false, "The roof is open to the sky. It has to be mended first."};
  if (placed_) { if (!placePlayer(home)) return {false, "You are not in " + name_ + "."}; } else if (const DeedResult go = goTo(home); !go.ok) return go;
  const int m = static_cast<int>(now_ % kDay); if (m > hm(8) && m < hm(18)) return {false, "It is the middle of the day. You lie there listening to other people work."};
  advance(minutesUntil(m, hm(7))); Person& me = P(player_); me.rest = 100; me.joy = clampf(me.joy + 10 * L(home).grade, 0, 100); me.injury = std::max(0.0f, me.injury - 0.08f); me.health = std::min(100.0f, me.health + 6);
  int others = 0; std::string near; for (Id i : houseOf(me).members) if (i != player_ && present(P(i), home)) { ++others; near = P(i).given; Rel& r = rel(i, player_); r.familiarity = clampf(r.familiarity + 2, 0, 100); r.affection = clampf(r.affection + 1, -100, 100); r.lastMetDay = today(); }
  return {true, others == 0 ? "You sleep in your own bed, and wake when the light gets to it." : others == 1 ? "You wake to the sound of " + near + " being quiet on your account." : "You wake because somebody small, or somebody trying to be quiet, has dropped something."};
}

// ---------------------------------------------------------------- a trade

std::string Town::workRefusal() const {
  if (player_ < 0) return "There is nobody to do it.";
  const Person& me = P(player_); if (me.away || !me.inTown) return "You are not in " + name_ + "."; if (me.business < 0) return "Nobody is expecting you anywhere. Ask an owner for work."; if (me.injury > 0.5f) return "You are too badly hurt to work.";
  const Business& b = B(me.business); if (!b.open || !L(b.place).usable()) return b.name + " is shut."; const int m = static_cast<int>(now_ % kDay); if (m < hm(5) || m > hm(20)) return "There is no work to be done at this hour.";
  return hearth_.shiftDay == today() && hearth_.shifts * 240 + hearth_.byHand >= 480 ? "You have done a full day already. Your hands won't close." : "";
}

DeedResult Town::workByHand(int minutes, float care) {
  if (const std::string no = workRefusal(); !no.empty()) return {false, no};
  const Id bid = P(player_).business, at = P(player_).act.place; if (at < 0 || (at != B(bid).place && at != B(bid).workplace)) return {false, "You would have to be at " + B(bid).name + "."};
  minutes = clampi(minutes, 1, 120); care = care >= 0 ? std::min(care, 1.0f) : 0; if (hearth_.shiftDay != today()) { hearth_.shiftDay = today(); hearth_.shifts = hearth_.byHand = 0; } hearth_.byHand += minutes; hearth_.lastWorked = today(); advance(minutes); if (P(player_).business != bid) return {false, "The place shut its doors around you."};
  Person& me = P(player_); Business& b = B(bid); const float part = static_cast<float>(minutes) / 240, before = me.earnedToday; float& skill = me.skill[static_cast<int>(b.kind)]; const float old = skill; workHours(me, static_cast<float>(minutes) / 60); skill = std::min(100.0f, skill + part * (0.2f + 0.8f * care) * (1 - skill / 105));
  if (b.owner != player_ && !b.civic) { float more = (me.earnedToday - before) * (care - 0.5f) * 0.6f; more = std::min(more, std::max(0.0f, b.coin)); b.coin -= more; houseOf(me).coin += more; me.earnedToday += more; }  // good work is noticed, and so is the other kind
  const float pay = me.earnedToday - before; std::vector<Id> with; for (Id i : b.staff) if (i != player_ && awakeHere(P(i), at)) { with.push_back(i); Rel& r = rel(i, player_); r.familiarity = clampf(r.familiarity + 3 * part, 0, 100); r.affection = clampf(r.affection + 1.2f * part, -100, 100); r.respect = clampf(r.respect + (care * 3 - 1) * part, -100, 100); r.lastMetDay = today(); }
  mastery(me, old); const int whole = static_cast<int>(pay * 10 + 0.5f); std::string t = pay < 0.05f ? "Done." : whole == 10 ? "1 coin." : std::to_string(whole / 10) + (whole % 10 ? "." + std::to_string(whole % 10) : std::string()) + " coins.";
  if (old < 20 && skill >= 20) return {true, t + " Nobody has to show you anything twice now."};
  if (old < 50 && skill >= 50) return {true, t + " Somebody asks you how it is done."};
  const uint64_t s = mix64(static_cast<uint64_t>(now_) * 31u + static_cast<uint64_t>(bid)); if (with.empty() || s % 5 != 0) return {true, t}; const Person& q = P(with[static_cast<size_t>((s >> 8) % with.size())]); const Rel* l = findRel(q.id, player_); const bool sour = l && l->affection < -15; const size_t k = static_cast<size_t>((s >> 20) % 3);
  static const char* const good[] = {"\"That's how it's done,\" says ", "\"Who taught you that?\" asks ", "Nobody says anything, and then you catch a nod from "}; static const char* const fair[] = {"\"It'll do,\" says ", "\"Is it lunch yet?\" asks ", "You find you are working in time with "}; static const char* const poor[] = {"\"We'll call that one practice,\" says ", "\"Were you looking at it?\" asks ", "It is quietly put behind a barrel by "}; static const char* const cold[] = {"\"Some of us are working,\" says ", "\"Are you still here?\" asks ", "Your tools have been moved again, by "};
  return {true, t + " " + (sour ? cold : care > 0.8f ? good : care > 0.35f ? fair : poor)[k] + q.given + "."};
}

DeedResult Town::workShift() {
  if (player_ < 0) return {false, ""};
  if (const std::string no = workRefusal(); !no.empty()) return {false, no};
  const Id bid = P(player_).business;
  if (hearth_.shiftDay != today()) { hearth_.shiftDay = today(); hearth_.shifts = hearth_.byHand = 0; } if (hearth_.shifts * 240 + hearth_.byHand > 240) return {false, "You have done most of a day already, and there aren't four hours left in you."};
  const Id at = B(bid).workplace >= 0 ? B(bid).workplace : B(bid).place; if (placed_) placePlayer(at); else if (const DeedResult go = goTo(at); !go.ok) return go;
  ++hearth_.shifts; hearth_.lastWorked = today(); advance(240); if (P(player_).business != bid) return {false, "The place shut its doors around you."};
  Person& me = P(player_); float& skill = me.skill[static_cast<int>(B(bid).kind)]; const float before = me.earnedToday, old = skill; workHours(me, 4); skill = std::min(100.0f, skill + 0.5f * (1 - skill / 105)); const float pay = me.earnedToday - before;
  int with = 0; for (Id i : B(bid).staff) if (i != player_ && awakeHere(P(i), at)) { ++with; Rel& r = rel(i, player_); r.familiarity = clampf(r.familiarity + 3, 0, 100); r.affection = clampf(r.affection + 1.2f, -100, 100); r.respect = clampf(r.respect + 1, -100, 100); r.lastMetDay = today(); }
  mastery(me, old); return {true, "Four hours at " + B(bid).name + (with ? ", with " + std::to_string(with) + (with == 1 ? " other" : " others") : std::string()) + ". You earned " + coinText(pay) + (old < 20 && skill >= 20 ? ", and nobody had to show you anything twice." : old < 50 && skill >= 50 ? ", and somebody asked you how it is done." : ".")};
}
void Town::mastery(Person& p, float before) { if (p.business < 0) return; const BizKind k = B(p.business).kind; if (before >= 84 || p.skill[static_cast<int>(k)] < 84) return; const int32_t e = happen(Ev::Mastery, p.id, None, B(p.business).place, 0, 1); noteLife(p.id, e); witness(e, B(p.business).place); }
DeedResult Town::quitWork() { if (player_ < 0 || P(player_).business < 0) return {false, "You have no work to leave."}; const Id b = P(player_).business; const bool mine = B(b).owner == player_; leaveJob(player_, Ev::Quit); return {true, mine ? "You hand over the keys to " + B(b).name + (B(b).owner >= 0 ? ". It is " + P(B(b).owner).given + "'s now." : ".") : "You say you won't be coming back to " + B(b).name + "."}; }

// Asking price: a shut shop needs its stock and tools paid for, and an open one its owner's good will as well.
float Town::shopPrice(Id business) const { const Business& b = B(business); return !b.open ? 180.0f : std::round(200 + clampf(b.coin, 0, 700) * 0.8f + clampf(b.incomeAvg, 0, 60) * 5); }
Id Town::playerShop() const { for (const Business& b : businesses_) if (player_ >= 0 && b.owner == player_ && b.open && !b.civic) return b.id; return None; }
DeedResult Town::buyShop(Id business) {
  if (player_ < 0 || business < 0 || business >= static_cast<Id>(businesses_.size())) return {false, ""};
  if (B(business).civic) return {false, "It belongs to everyone, which is to say it is not for sale."};
  if (B(business).owner == player_) return {false, "It is already yours."};
  if (playerShop() >= 0) return {false, "You have one already, and there is only one of you."};
  if (outcast()) return {false, "Nobody here will sell to you."};
  if (!L(B(business).place).usable()) return {false, "It has to be mended first."};
  const float price = shopPrice(business); const Id was = B(business).open ? B(business).owner : None;
  if (was >= 0) {
    if (const DeedResult near = approach(was); !near.ok) return near;
    const Person& o = P(was); if (asleep(o)) return {false, o.given + " is asleep."}; const Rel* r = findRel(was, player_); const float like = r ? r->affection : 0;
    const bool tired = ageOn(o, today()) > 57 || B(business).coin < 110 || B(business).troubledWeeks > 0 || (o.dream != Dream::OwnBusiness && o.trait[Ambition] < 0.1f); if (like < 5 || (!tired && like < 45)) { advance(2); return {false, like < 5 ? "\"To you? No,\" says " + o.given + "." : "\"I've put my life into this place,\" says " + o.given + ". \"Ask me when I'm old.\""}; }
  } else if (B(business).open) return {false, "Nobody can say who owns it."}; else if (const DeedResult go = placed_ ? DeedResult{placePlayer(B(business).place), "You are not in " + name_ + "."} : goTo(B(business).place); !go.ok) return go;
  if (houseOf(P(player_)).coin < price) return {false, (was >= 0 ? P(was).given + " wants " : std::string("It would take ")) + coinText(price) + ", and you have " + coinText(houseOf(P(player_)).coin) + "."};
  houseOf(P(player_)).coin -= price; Business& b = B(business); if (was >= 0) { houseOf(P(was)).coin += price; Rel& r = rel(was, player_); r.trust = clampf(r.trust + 8, -100, 100); } else { b.coin = price; b.open = true; b.troubledWeeks = 0; }
  b.owner = player_; if (static_cast<int>(b.staff.size()) + (P(player_).business == b.id ? 0 : 1) > b.slots) { Id last = None; for (Id i : b.staff) if (i != was) last = i; if (last >= 0) leaveJob(last, Ev::LaidOff); } if (P(player_).business != b.id) hire(player_, b.id); b.owner = player_;
  if (b.kind != BizKind::Tavern && b.kind != BizKind::Mine && !P(player_).family.empty()) { b.name = P(player_).family + "'s " + placeKindName(b.kind); L(b.place).name = b.name; }
  const int32_t e = was >= 0 ? happen(Ev::Bought, player_, was, b.place, price, 2) : happen(Ev::Opened, player_, None, b.place, 0, 2); noteLife(player_, e); witness(e, b.place); hearth_.lastWorked = today(); advance(10);
  return {true, was >= 0 ? P(was).given + " counts it, and then stands there a moment too long. " + b.name + " is yours. They will stay on, if you'll have them." : "You take the boards down yourself. People stop to look. " + b.name + " is open."};
}
DeedResult Town::shopMoney(int amount) {
  const Id i = playerShop(); if (i < 0) return {false, "You have no business of your own."}; Business& b = B(i); Household& h = houseOf(P(player_)); const float v = static_cast<float>(std::abs(amount)); if (P(player_).away) return {false, "You are not in " + name_ + "."};
  if (amount > 0) { if (h.coin < v) return {false, "You don't have that much."}; h.coin -= v; b.coin += v; return {true, "You put " + coinText(v) + " in the strongbox."}; }
  if (b.coin < v + 40) return {false, "That would leave nothing for wages."};
  b.coin -= v; h.coin += v; return {true, "You take " + coinText(v) + " out of the strongbox."};
}
DeedResult Town::offerWork(Id who) {
  const Id i = playerShop(); if (i < 0) return {false, "You have no work to offer."}; if (const DeedResult near = approach(who); !near.ok) return near; const Person& p = P(who); const int a = ageOn(p, today()); const std::string n = p.given; if (asleep(p)) return {false, n + " is asleep."};
  if (p.business == i) return {false, n + " already works for you."};
  if (p.visitor) return {false, "\"I don't live here,\" says " + n + "."};
  if (a < 14 || a > 66) return {false, a < 14 ? n + " is a child." : "\"At my age?\" says " + n + "."};
  if (static_cast<int>(B(i).staff.size()) >= B(i).slots) return {false, "You have as many people as there is room for."};
  const Rel* r = findRel(who, player_); const float like = r ? r->affection + r->trust * 0.4f : 0; const bool boss = p.business >= 0 && B(p.business).owner == who; const float want = boss ? 999.0f : p.business < 0 ? -8.0f : p.unhappyDays > 20 ? 14.0f : 42.0f; advance(3); if (like < want) return {false, boss ? "\"I work for myself,\" says " + n + "." : "\"I'm all right where I am,\" says " + n + "."};
  hire(who, i); Rel& k = rel(who, player_); k.respect = clampf(k.respect + 6, -100, 100); k.affection = clampf(k.affection + 4, -100, 100); return {true, "\"When do I start?\" says " + n + ". They are already looking at the shelves."};
}
DeedResult Town::dismiss(Id who) {
  const Id i = playerShop(); if (i < 0 || who < 0 || who >= static_cast<Id>(people_.size()) || P(who).business != i || who == player_) return {false, "They don't work for you."}; leaveJob(who, Ev::LaidOff); Rel& k = rel(who, player_); k.affection = clampf(k.affection - 16, -100, 100); k.trust = clampf(k.trust - 12, -100, 100); return {true, P(who).given + " takes their coat off the hook and doesn't look at you."};
}

// ---------------------------------------------------------------- somebody to come home to

DeedResult Town::suit(Suit what, Id who) {
  if (player_ < 0 || who < 0 || who >= static_cast<Id>(people_.size())) return {false, ""};
  if (what == Suit::PartWays) {
    if (P(player_).partner != who) return {false, "You are not together."};
    const std::string n = P(who).given; const bool wed_ = P(who).bond == Bond::Married; part(who); Rel& r = rel(who, player_); r.affection = clampf(r.affection - (wed_ ? 45.0f : 28.0f), -100, 100); r.trust = clampf(r.trust - 30, -100, 100); advance(5); return {true, wed_ ? "You say it in the kitchen. " + n + " goes on drying the same cup." : n + " nods for a long time, and then asks you to go."};
  }
  if (const DeedResult near = approach(who); !near.ok) return near;
  const Person& q = P(who); const std::string n = q.given; const int day = today(); if (asleep(q)) return {false, n + " is asleep."}; if (ageOn(q, day) < 18 || ageOn(P(player_), day) < 18) return {false, "No."}; const float c = compat(q, P(player_)); Rel& r = rel(who, player_);
  switch (what) {
    case Suit::AskOut:
      if (P(player_).partner == who) return {false, "You are already walking out together."};
      if (P(player_).partner >= 0) return {false, "You think of " + P(P(player_).partner).given + ", and say something about the weather instead."};
      if (q.partner >= 0) return {false, n + " says, kindly, that they are spoken for."};
      advance(3); if (!attractedTo(P(who), P(player_))) return {false, "\"I like you,\" says " + n + ". \"Not like that. I hope that's all right.\""}; if (r.affection < 24 || r.attraction < 16) { r.familiarity = clampf(r.familiarity + 3, 0, 100); return {false, r.affection < 10 ? n + " laughs, and then sees that you mean it. \"I hardly know you.\"" : "\"Ask me again,\" says " + n + ". \"Not today. But ask me again.\""}; }
      startCourting(P(player_), P(who)); { Rel& k = rel(player_, who); k.affection = std::max(k.affection, 40.0f); k.attraction = std::max(k.attraction, 40.0f); } return {true, "\"I thought you'd never say it,\" says " + n + ". By tonight the whole street will know."};
    case Suit::Evening: {
      if (P(player_).partner != who) return {false, "You are not together."};
      const int m = static_cast<int>(now_ % kDay); if (m < hm(16) || m > hm(22)) return {false, "The evening would be better."}; if (hearth_.eveningDay == day) return {false, "You have had today. Leave something for tomorrow."}; if (q.act.kind == Act::Work && q.arriveT <= now_) return {false, n + " is still working."};
      hearth_.eveningDay = day; const bool wet = weather_.rain > 0.3f; const float gain = std::max(1.5f, 5 + 7 * c) * (1 - std::max(0.0f, r.affection) * 0.007f); r.affection = clampf(r.affection + gain, -100, 100); r.trust = clampf(r.trust + gain * 0.8f, -100, 100); r.attraction = clampf(r.attraction + std::max(1.0f, 3 + 4 * c), 0, 100); r.familiarity = clampf(r.familiarity + 6, 0, 100); r.lastMetDay = day; { Person& s = P(who); s.joy = clampf(s.joy + 22, 0, 100); s.social = clampf(s.social + 25, 0, 100); Person& me = P(player_); me.joy = clampf(me.joy + 22, 0, 100); }
      const bool good = c > 0.25f; advance(100); static const char* const dry[] = {" tells you about the worst day of their life as if it were a joke.", " knows the name of every bird, or says they do.", " falls asleep against your shoulder in the middle of a sentence."}; static const char* const plain[] = {" is quiet, and so are you. It is not a bad quiet.", " disagrees with you about nearly everything, and stays anyway.", " asks what you want, and you find you have to think about it."}; const size_t k = static_cast<size_t>((day + who) % 3);
      return {true, (wet ? "You sit by the fire at the tavern while it rains. " : "You walk by the water until it is too dark to see it. ") + n + (good ? dry[k] : plain[k])}; }
    case Suit::Propose: {
      if (P(player_).partner != who) return {false, "You are not together."};
      if (q.bond == Bond::Married) return {false, "You did that already. " + n + " still has the ribbon."};
      if (q.bond == Bond::Betrothed) return {false, "It is already arranged."};
      advance(5);
      const int days = day - P(who).bondDay; if (days < 14) return {false, "\"We've been walking out for " + std::to_string(std::max(1, days)) + (days < 2 ? " day" : " days") + ",\" says " + n + ". \"Ask me when you know how I take my tea.\""}; if (r.affection < 45 || r.trust < 15) return {false, n + " takes your hand, and doesn't say yes. \"Not yet,\" they say. \"I'm not sure of us yet.\""};
      Person &me = P(player_), &s = P(who); me.bond = s.bond = Bond::Betrothed; me.bondDay = s.bondDay = today(); const int32_t e = happen(Ev::Betrothal, player_, who, me.act.place, 0, 2); noteLife(player_, e); noteLife(who, e); witness(e, me.act.place); for (Id i : houseOf(s).members) if (i != who) learn(P(i), e, player_, None, 0, 1);
      const int wait = (kRestDay - dateOf(now_).weekday + kDaysPerWeek) % kDaysPerWeek + 7; const Minute start = now_ - now_ % kDay + wait * kDay + hm(13); gatherings_.push_back({GatherKind::Wedding, meetingPlace(PlaceKind::Temple), start, start + 180, player_, who, false});
      return {true, n + " says yes before you have finished asking. The wedding is on Restday week, " + std::to_string(wait) + " days from now. Be in " + name_ + "."}; }
    default: return {false, ""};
  }
}
// They separate, and whoever is not the player goes.
void Town::part(Id who) { endBond(P(who), false); }
// Once a week: what whoever loves the player makes of how they are treated.
void Town::cherish(Person& p) {
  Rel& r = rel(p.id, player_); const int day = today(), gone = day - r.lastMetDay; if (gone > 28) { r.affection = clampf(r.affection - 2.5f, -100, 100); p.joy = clampf(p.joy - 12, 0, 100); }
  if (p.bond == Bond::Courting) { if (r.affection < 10 || (day - p.bondDay > 330 && rng_.chance(0.06f))) part(p.id); }
  else if (p.bond == Bond::Betrothed) { bool set = false; for (const Gathering& g : gatherings_) set = set || (g.kind == GatherKind::Wedding && (g.a == p.id || g.b == p.id)); if (!set) part(p.id); }
  else if (p.bond == Bond::Married && r.affection < -25 && rng_.chance(0.15f)) part(p.id);
}
// The hour of the wedding. If the player is anywhere in town, they are there.
void Town::playerWeds(const Gathering& g) {
  const Id who = g.a == player_ ? g.b : g.a; Person& me = P(player_);
  if (!me.inTown || me.away) { const int32_t e = happen(Ev::Jilted, player_, who, g.place, 0, 3); witness(e, g.place); noteLife(player_, e); noteLife(who, e); for (Id i : houseOf(P(who)).members) if (i != who) learn(P(i), e, player_, None, 0, 1); endBond(P(who), false); Rel& r = rel(who, player_); r.affection = clampf(r.affection - 70, -100, 100); r.trust = clampf(r.trust - 80, -100, 100); return; }
  if (me.act.place != g.place) { std::vector<Id>& o = L(me.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), player_), o.end()); me.act.place = g.place; L(g.place).occupants.push_back(player_); me.from = None; me.departT = me.arriveT = now_; }
  const std::string family = me.family; const int16_t house = me.house; wed(P(g.a), P(g.b)); Person& s = P(who); P(player_).family = family; P(player_).house = house; if (!family.empty() && bretonnian(s.folk)) { s.family = family; s.house = house; }
  hearth_.bought = playerHome() >= 0; hearth_.missed = 0; Rel& r = rel(who, player_); r.affection = clampf(r.affection + 15, -100, 100);
}
void Town::expect(Person& p) {
  const int day = today(), a = ageOn(p, day); if (p.pregnantUntil > 0 && day >= p.pregnantUntil) giveBirth(p);
  if (!p.female || p.bond != Bond::Married || p.partner < 0 || p.pregnantUntil != 0 || a < 19 || a > 43 || P(p.partner).female || !hearth_.hopes || !P(p.partner).inTown) return;
  if (!p.inTown) return;
  int small = 0; bool infant = false; for (Id c : p.children) if (P(c).alive) { ++small; infant = infant || day - P(c).birthDay < 400; } if (rng_.chance((infant ? 0.0f : small < 3 ? 1.6f : 0.5f) * (a > 36 ? 0.5f : 1.0f) / kDaysPerYear)) { p.pregnantUntil = day + 252; p.unbornFather = p.partner; }
}
DeedResult Town::adopt() {
  if (player_ < 0) return {false, ""};
  const Id home = playerHome(), temple = findPlace(PlaceKind::Temple, None); const int day = today(); if (home < 0 || !L(home).usable()) return {false, "They would want to see where the child would sleep."}; if (temple < 0) return {false, "There is no temple here to ask."}; if (outcast()) return {false, "Nobody here would give you a child."};
  if (ageOn(P(player_), day) < 21) return {false, "\"You're hardly grown yourself,\" they say."};
  if (day - hearth_.adoptDay < 120) return {false, "There is nobody who needs a home just now, and they are glad to be able to say so."};
  if (houseOf(P(player_)).members.size() >= 8) return {false, "There isn't a bed left."};
  if (houseOf(P(player_)).coin < 20) return {false, "A child needs shoes. Come back with 20 coins."};
  if (placed_) { if (!placePlayer(temple)) return {false, "You are not in " + name_ + "."}; } else if (const DeedResult go = goTo(temple); !go.ok) return go; const int m = static_cast<int>(now_ % kDay); if (m < hm(7) || m > hm(20)) return {false, "Come back in daylight."};
  hearth_.adoptDay = day; houseOf(P(player_)).coin -= 20; B(L(temple).business).coin += 20; const bool girl = rng_.chance(0.5f); const int years = rng_.between(1, 8), days = rng_.below(kDaysPerYear); const Folk kind = pickFolk(rng_); Person& c = newPerson(girl, day - years * kDaysPerYear - days, P(player_).family, kind); const Id id = c.id, mate = P(player_).bond == Bond::Married ? P(player_).partner : None;
  for (float& t : c.trait) t = clampf(rng_.bell() * 0.45f, -1, 1);
  chooseDream(c); if (P(player_).female) c.mother = player_; else c.father = player_; if (mate >= 0) { if (c.mother < 0) c.mother = mate; else c.father = mate; P(mate).children.push_back(id); } P(player_).children.push_back(id); joinHousehold(id, P(player_).household);
  c.act = {}; c.act.place = temple; L(temple).occupants.push_back(id); c.settledT = c.departT = c.arriveT = now_; scheduleWake(c, now_ + 5); const int32_t e = happen(Ev::Adopted, player_, id, temple, 0, 2); noteLife(player_, e); noteLife(id, e); if (mate >= 0) noteLife(mate, e); witness(e, temple);
  for (Id q : houseOf(P(player_)).members) if (q != id) { Rel& r = rel(q, id); r.affection = 50; r.trust = 40; r.familiarity = 40; Rel& s = rel(id, q); s.affection = q == player_ ? 38.0f : 28.0f; s.trust = 25; s.familiarity = 30; }
  advance(30); const Person& k = P(id);
  return {true, k.given + " is " + std::to_string(years) + (years == 1 ? " year" : " years") + " old, and has one bag. They hold your sleeve, not your hand, all the way home."};
}
bool Town::playersChild(Id who) const { if (player_ < 0 || who < 0 || who >= static_cast<Id>(people_.size())) return false; const std::vector<Id>& c = P(player_).children; return std::find(c.begin(), c.end(), who) != c.end(); }
bool Town::nameChild(Id who, const std::string& given) { if (!playersChild(who) || given.empty() || given.size() > 24 || ageOn(P(who), today()) > 0) return false; P(who).given = given; return true; }
DeedResult Town::teach(Id who) {
  if (!playersChild(who)) return {false, "It isn't your place."};
  if (const DeedResult near = approach(who); !near.ok) return near;
  const std::string n = P(who).given; if (asleep(P(who))) return {false, n + " is asleep."}; if (ageOn(P(who), today()) < 7) return {false, n + " would rather show you a stone."}; if (hearth_.teachDay == today()) return {false, "That is enough for one day."};
  const Person& me = P(player_); int k = 0; for (int i = 1; i < kBizKinds; ++i) if (me.skill[i] > me.skill[k]) k = i; if (me.skill[k] < 8) return {false, "You would have to be good at something first."}; const float top = me.skill[k]; hearth_.teachDay = today(); float& s = P(who).skill[k]; const bool done = s >= top; if (!done) s = std::min(top, s + 2.5f + top * 0.02f);
  Rel& r = rel(who, player_); r.affection = clampf(r.affection + 2, -100, 100); r.respect = clampf(r.respect + 3, -100, 100); r.lastMetDay = today(); advance(120); return {true, done ? n + " corrects you, and is right." : "You show " + n + " how the " + lowerName(placeKindName(static_cast<PlaceKind>(k))) + " trade is done. They get it wrong, and then less wrong."};
}

// Every midnight, for whichever town the player's record is in.
void Town::hearthDay() {
  if (player_ < 0 || P(player_).household < 0) return;
  const int day = today(); { const Household& h = houseOf(P(player_)); const bool here = P(player_).inTown && !P(player_).away;
    if (P(player_).business >= 0) { const Id b = P(player_).business; if (here && hearth_.regular && (hearth_.shiftDay != day - 1 || (hearth_.shifts == 0 && hearth_.byHand < 360)) && dateOf(now_ - 1).weekday != kRestDay && P(player_).injury < 0.4f && B(b).open && L(B(b).place).usable()) { const float old = P(player_).skill[static_cast<int>(B(b).kind)]; workHours(P(player_), hearth_.shiftDay == day - 1 ? 7 - static_cast<float>(hearth_.byHand) / 60 : 7.0f); hearth_.lastWorked = day; mastery(P(player_), old); } if (B(b).owner != player_ && day - std::max(hearth_.lastWorked, P(player_).jobDay) > 16) leaveJob(player_, Ev::LaidOff); }
    if (h.home >= 0 && h.members.size() == 1 && !hearth_.bought && day >= hearth_.rentDue) {
      const float rent = homeRent(h.home); hearth_.rentDue += 7; if (houseOf(P(player_)).coin >= rent) { houseOf(P(player_)).coin -= rent; treasury_ += rent; } else if (++hearth_.missed >= 3) { const Id was = h.home; if (L(was).household == h.id) L(was).household = None; houseOf(P(player_)).home = None; hearth_.missed = 0; const int32_t e = happen(Ev::Evicted, player_, None, was, 0, 1); noteLife(player_, e); witness(e, was); } }
  }
  Household& h = houseOf(P(player_)); if (P(player_).partner >= 0 && P(player_).inTown) { Rel& k = rel(player_, P(player_).partner); k.lastMetDay = day; }
  if (h.members.size() < 2) return;
  if (P(player_).inTown) for (Id i : std::vector<Id>(h.members)) if (i != player_ && P(i).inTown) { Rel& k = rel(i, player_); k.lastMetDay = day; k.familiarity = clampf(k.familiarity + 0.5f, 0, 100); const float level = 38 + compat(P(i), P(player_)) * 30; if (k.affection < level && k.affection > -20) k.affection += 0.25f; }  // living together does most of the work
  bool other = false; for (Id i : h.members) other = other || (i != player_ && P(i).inTown && ageOn(P(i), day) >= 16);
  if (!other) { const float need = static_cast<float>(h.members.size()) * 3; for (Good g : {Good::Bread, Good::Vegetables, Good::Fish, Good::Meat}) if (rations(h) < need) buyFor(h, g, need); }  // somebody has to do the shopping
}

// ---------------------------------------------------------------- those who come after

int Region::homeTown() const { for (int t = 0; t < size(); ++t) if (town(t).playerHome() >= 0) return t; return -1; }
int Region::loveTown() const { for (int t = 0; t < size(); ++t) if (town(t).player_ >= 0 && town(t).P(town(t).player_).partner >= 0) return t; return -1; }
DeedResult Region::takeHome(Id place, bool buy) {
  sync(); if (player_ < 0 || outside_) return {false, "You are not in a town."}; const int was = homeTown(); if (was >= 0 && was != player_) { Town& o = at(was); if (o.houseOf(o.P(o.player_)).members.size() > 1) return {false, "Your family lives in " + o.name_ + "."}; } if (const int l = loveTown(); l >= 0 && l != player_ && town(l).P(town(l).player_).bond == Bond::Married) return {false, "You are married, and " + town(l).P(town(l).P(town(l).player_).partner).given + " lives in " + town(l).name_ + "."};
  if (const std::string no = town(player_).whyNoHome(place, buy); !no.empty()) return {false, no};
  std::string more; if (was >= 0 && was != player_) { const float before = at(was).houseOf(at(was).P(at(was).player_)).coin; at(was).leaveHome(); Household& h = at(was).houseOf(at(was).P(at(was).player_)); const float got = h.coin - before; h.coin -= got; at(player_).houseOf(at(player_).P(at(player_).player_)).coin += got; more = " You let the place in " + town(was).name_ + " go."; }
  DeedResult r = at(player_).takeHome(place, buy); r.text += more; sync(); return r;
}
DeedResult Region::suit(Suit what, Id who) {
  sync(); if (player_ < 0 || outside_) return {false, "You are not in a town."}; if (const int l = loveTown(); l >= 0 && l != player_ && what == Suit::AskOut) return {false, "You think of " + town(l).P(town(l).P(town(l).player_).partner).given + " in " + town(l).name_ + ", and say something about the weather instead."};
  if (const int h = homeTown(); what == Suit::Propose && h >= 0 && h != player_) return {false, "You live in " + town(h).name_ + ". You would have to give that up first, and find somewhere here."};
  const DeedResult r = at(player_).suit(what, who); sync(); return r;
}
void Region::setPlayerBody(bool female) { for (auto& t : towns_) if (t->player_ >= 0) t->P(t->player_).female = female; }

std::vector<Heir> Region::heirs() const {
  std::vector<Heir> out; auto offer = [&](const Town& c, Id i, const std::string& how) { if (i < 0) return; const int32_t soul = c.P(i).soul; if (soul == kPlayerSoul) return; for (const Heir& h : out) if (h.soul == soul) return; const int t = homeOf(soul); if (t < 0 || t >= size()) return; const Id l = town(t).localOf(soul); if (l < 0) return; const Person& p = town(t).P(l); if (!town(t).resident(p) || town(t).age(p) < 18 || p.household < 0) return; out.push_back({static_cast<int16_t>(t), l, soul, how}); };
  for (int pass = 0; pass < 3; ++pass) for (const auto& u : towns_) { const Town& c = *u; if (c.player_ < 0) continue; const Person& me = c.P(c.player_);
    if (pass == 0) for (Id k : me.children) offer(c, k, c.P(k).female ? "your daughter" : "your son");
    if (pass == 1 && me.bond == Bond::Married) offer(c, me.partner, c.P(me.partner).female ? "your wife" : "your husband");
    if (pass == 2) for (Id k : me.children) for (Id g : c.P(k).children) offer(c, g, c.P(g).female ? "your granddaughter" : "your grandson"); }
  return out;
}
DeedResult Region::nameHeir(int32_t soul) { for (const Heir& h : heirs()) if (h.soul == soul) { life_->chosen = soul; return {true, "You tell " + town(h.town).P(h.who).given + " where everything is kept."}; } return {false, "They can't carry this on for you."}; }
DeedResult Region::handOver(int32_t soul) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0 || wilds_->facing >= 0) return {false, "Not now. Get back to a town first."}; if (const int h = homeTown(); h >= 0 && h != player_) return {false, "That is something to do at home, in " + town(h).name_ + "."}; bool ok = false; for (const Heir& h : heirs()) ok = ok || h.soul == soul; if (!ok) return {false, "They can't carry this on for you."};
  if (!life_->dying && town(player_).age(town(player_).P(town(player_).player_)) < 45) return {false, "You are not old enough to be tired of it."};
  const std::string text = passOn(soul, life_->dying != 0); return {true, text};
}
void Region::mortality() {
  Life& w = *life_; if (player_ < 0) return; Rng d; d.s = w.dice; const int32_t day = static_cast<int32_t>(now_ / kDay); const int a = town(player_).age(town(player_).P(town(player_).player_));
  if (!w.dying && a >= 55 && town(player_).aging_ && (!w.returns || day - w.backDay > 84)) { float hazard = 0.0013f; for (int y = 25; y < a; ++y) hazard *= 1.09f; if (d.chance(hazard / kDaysPerYear)) { w.dying = day + 4; w.how = DeathBy::Years; } } w.dice = d.s;
  if (!w.dying || day < w.dying || outside_ || depths_->inside >= 0 || !town(player_).P(town(player_).player_).inTown || town(player_).P(town(player_).player_).away) return;
  if (const int h = homeTown(); h >= 0 && h != player_) { leaveTown(); enterTown(h); }  // somebody brings them home
  if (w.returns) { comeBack(); return; }
  const std::vector<Heir> all = heirs(); int32_t to = -1; for (const Heir& h : all) if (h.soul == w.chosen) to = h.soul; if (to < 0 && !all.empty()) to = all[0].soul; passOn(to, true);
}

DeedResult Region::setReturns(bool on) {
  life_->returns = on; return {true, on ? "If you die, you will get up again. Nobody will be able to say why." : "When you die, somebody else will carry on."};
}
void Region::comeBack() {
  static const char* const line[] = {
    "You died. Everybody in the room was sure of it. Some hours later you opened your eyes and asked what time it was. Nobody can explain it, and neither can you.",
    "They had closed your eyes and sent for somebody to sit with you. Then you asked for water. Nobody can explain it, and neither can you.",
    "The rope broke. They tied another, and that broke too. Nobody in the square wanted to be the one to try it a third time, so they let you walk home."};
  Life& w = *life_; Town& c = at(player_); const Id me = c.player_; Person& p = c.P(me); w.dying = 0; ++w.back; w.backDay = c.today(); w.word = line[static_cast<int>(w.how)]; w.how = DeathBy::Years;
  p.illness = 0; p.injury = std::min(p.injury, 0.35f); p.health = std::max(p.health, 55.0f); p.food = p.rest = 80;
  const Id where = p.act.place; const int32_t e = c.happen(Ev::GotUp, me, None, where, 0, 3); c.noteLife(me, e); c.witness(e, where); if (p.household >= 0) for (Id i : c.houseOf(p).members) if (i != me && c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 1);
}
std::string Town::backTalk(const Person& p) const {
  if (!life_ || life_->back < 1 || player_ < 0 || p.player || p.visitor || p.act.kind == Act::Jail) return "";
  const int ago = today() - life_->backDay; if (ago < 0 || ago > 12) return ""; const bool home = p.household == P(player_).household; const Rel* r = findRel(p.id, player_); const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 53u + static_cast<uint64_t>(today()));
  bool knows = false; for (const Event& e : events_) if (e.kind == Ev::GotUp && e.a == player_) { knows = home; for (const Memory& m : p.memories) knows = knows || m.event == e.id; } if (!knows) return "";
  if (age(p) < 12) return "Did it hurt? Mum says I'm not to ask. Did it, though?";
  if (home) { static const char* const s[] = {"I held your hand until it went cold. Then you wanted breakfast. I made it. I don't know what else a person does.", "I keep waking up to check. Don't tell me to stop.", "I had started thinking about what to say at the grave. It was good, too. I hope you never hear it."}; return h % 2 ? s[(h >> 5) % 3] : ""; }
  if (h % 3) return "";
  static const char* const s[] = {"They told me you were dead. I'd got my good coat out.", "You'll forgive me if I don't shake hands. Not yet.", "My aunt says it's a miracle. My uncle says it's a bad doctor. They aren't speaking."};
  return r && r->affection < -20 ? "So you're up, then. Well. I said some things when I thought you weren't." : p.trait[Worry] > 0.5f ? "You were dead. People don't mention it, so I'm mentioning it. You were dead." : s[(h >> 5) % 3];
}

// The player becomes somebody else, and whoever they were is an ordinary person again, living or dead.
std::string Region::passOn(int32_t soul, bool dies) {
  Life& w = *life_; const int T = player_; Town& c = at(T); const Id old = c.player_; const int32_t today = c.today(); const std::string was = c.fullName(old), given = c.P(old).given; const bool stranger = soul < 0;
  Forebear f; f.name = was; f.born = c.P(old).birthDay; f.ended = today; f.town = static_cast<int16_t>(T); f.died = dies; f.soul = (T << 20) | old;
  if (stranger) {  // there is always somebody with the name
    const bool girl = c.rng_.chance(0.5f); const int years = c.rng_.between(20, 26), days = c.rng_.below(kDaysPerYear); Person& n = c.newPerson(girl, today - daysLivedAt(c.P(old).folk, years) - days, c.P(old).family, c.P(old).folk); for (float& t : n.trait) t = clampf(c.rng_.bell() * 0.4f, -1, 1); soul = n.soul; const Id at_ = c.P(old).act.place; n.act = {}; n.act.place = at_; c.L(at_).occupants.push_back(n.id); n.settledT = n.arriveT = n.departT = now_; c.joinHousehold(n.id, c.P(old).household);
  }
  const int H = homeOf(soul); Town& d = at(H); const Id heir = d.localOf(soul); const bool child = [&] { for (Id k : c.P(old).children) if (c.P(k).soul == soul) return true; return false; }(); const int8_t gift = [&]() -> int8_t { const Mage* g = magic_->find(soul); return g ? static_cast<int8_t>(g->school) : static_cast<int8_t>(-1); }(); const float power = gift >= 0 ? magic_->find(soul)->power : 0;
  // What is left to them.
  { Household &from = c.houseOf(c.P(old)), &to = d.houseOf(d.P(heir)); if (&from != &to) { const float share = from.members.size() == 1 && dies ? from.coin : from.coin * 0.5f; from.coin -= share; to.coin += share;
      bool grown = false; for (Id i : from.members) grown = grown || (i != old && c.age(c.P(i)) >= 18 && (c.P(i).inTown || c.P(i).away)); if (H == T && dies && !grown) for (Id i : std::vector<Id>(from.members)) if (i != old) c.joinHousehold(i, d.P(heir).household); } }
  if (H == T && d.age(d.P(heir)) >= 18 && d.P(heir).business >= 0 && c.B(d.P(heir).business).owner == heir) {} else if (const Id shop = c.playerShop(); shop >= 0 && H == T) { if (static_cast<int>(c.B(shop).staff.size()) >= c.B(shop).slots) c.leaveJob(old, Ev::Count); c.B(shop).owner = heir; if (c.P(heir).business != shop) c.hire(heir, shop); c.B(shop).owner = heir; const int32_t e = c.happen(Ev::Inherited, heir, old, c.B(shop).place, 0, 2); c.noteLife(heir, e); }
  if (dies) c.die(c.P(old)); else { const int32_t e = c.happen(Ev::PassedOn, old, H == T ? heir : c.localOf(soul), c.P(old).act.place, 0, 2); c.noteLife(old, e); if (H == T) c.noteLife(heir, e); c.witness(e, c.P(old).act.place); }
  f.heir = d.fullName(heir);
  // Every town's record of the two of them changes places.
  std::vector<int> knew; const float regard_ = child ? 0.35f : 0.2f; std::vector<std::vector<Rel>> kept(towns_.size());
  for (int t = 0; t < size(); ++t) {
    Town& u = at(t); const Id gone = u.player_, next = u.localOf(soul); u.player_ = None;
    if (gone >= 0) {
      knew.push_back(t); Person& p = u.P(gone); if (t != T) { if (p.partner >= 0) u.endBond(p, true); if (p.business >= 0) u.leaveJob(gone, Ev::Count); for (Business& b : u.businesses_) if (b.owner == gone) u.pickHeir(b, p); Household& h = u.houseOf(p); u.treasury_ += h.coin; h.coin = 0; p.alive = !dies; if (dies) p.deathDay = today; p.inTown = p.away = false; } if (t != T) { Household& h = u.houseOf(p); h.members.erase(std::remove(h.members.begin(), h.members.end(), gone), h.members.end()); p.household = None; }
      p.soul = f.soul; p.player = false; p.livesIn = static_cast<int16_t>(T); p.faction = -1; p.rank = 0; if (t != T) u.souls_[p.soul] = gone; u.hearth_ = {};
      for (const Person& q : u.people_) if (q.id != gone && q.id != next && q.alive) if (const Rel* r = u.findRel(q.id, gone); r && std::fabs(r->affection) > 12) { Rel k = *r; k.other = q.id; kept[ix(t)].push_back(k); }
    }
    if (next >= 0) {
      if (soul >> 20 != t) u.souls_.erase(soul);
      Person& p = u.P(next); p.soul = kPlayerSoul; p.player = true; p.endT = INT64_MAX; u.player_ = next; u.hearth_ = {}; u.hearth_.lastWorked = today; p.wantedFor = None; p.illness = 0; p.jailUntilDay = 0; p.food = p.rest = 80;
      if (t != H) { p.inTown = p.away = p.visitor = false; p.livesIn = -1; p.act = {}; p.act.place = u.findPlace(PlaceKind::Gate, None); if (p.household < 0 || u.houseOf(p).guest) { p.household = None; u.joinHousehold(next, u.newHousehold(None, 0)); } }  // they may have been here as a guest
      else { const Id at_ = p.act.place; p.act = {}; p.act.place = at_; p.from = None; p.departT = p.arriveT = p.settledT = u.now_; u.hearth_.bought = true; u.placed_ = c.placed_; }
    }
  }
  player_ = H; wilds_->facing = -1; wilds_->bound = -1;
  moved_.erase(std::remove_if(moved_.begin(), moved_.end(), [&](const Moved& m) { return m.soul == soul || m.soul == f.soul; }), moved_.end());
  for (int t : knew) { const Id me = meetPlayer(t); Town& u = at(t); for (const Rel& k : kept[ix(t)]) { if (k.other == me) continue; Rel& r = u.rel(k.other, me); r.affection = clampf(r.affection + k.affection * regard_, -100, 100); r.trust = clampf(r.trust + k.trust * regard_, -100, 100); r.familiarity = std::max(r.familiarity, k.familiarity * 0.3f); } }
  if (!dies) { Person& p = c.P(old); for (float& t : p.trait) t = clampf(t + c.rng_.bell() * 0.3f, -1, 1); c.chooseDream(p); p.faith = p.joy = p.social = 60; p.likesWomen = p.likesMen = true; const Id at_ = p.act.place; p.act = {}; p.act.place = at_; p.settledT = p.departT = p.arriveT = c.now_; p.joblessDays = 0; c.scheduleWake(p, c.now_ + 5); }
  if (c.mayor_ >= 0 && c.P(c.mayor_).player) c.election();
  if (d.mayor_ >= 0 && d.P(d.mayor_).player) d.election();
  // What the rest of the world knew them as.
  ties_.erase(std::remove_if(ties_.begin(), ties_.end(), [&](const Tie& t) { return t.a == soul || t.b == soul; }), ties_.end());
  { Powers& p = *powers_; for (Power& q : p.list) { if (q.lead == kPlayerSoul) q.lead = -2; if (q.lead == soul) q.lead = kPlayerSoul; } if (p.lord == kPlayerSoul) p.lord = -1; if (p.lord == soul) p.lord = kPlayerSoul; p.schemes.erase(std::remove_if(p.schemes.begin(), p.schemes.end(), [&](const Scheme& s) { return s.agent == soul || s.target == soul || s.agent == kPlayerSoul || s.target == kPlayerSoul; }), p.schemes.end());
    const Person& n = d.P(heir); if (n.faction >= 0) { p.mine = n.faction; p.rank = n.rank; } else if (p.mine >= 0) p.rank = Sworn; p.favour = p.rank >= RightHand ? 60.0f : p.rank >= Captain ? 24.0f : 0.0f; p.task = {}; for (float& r : p.regard) r *= 0.5f; setPlayerFaction(); }
  { Magic& m = *magic_; for (float& k : m.known) k = child ? k * 0.2f : 0.0f; for (float& k : m.known) if (k < 3) k = 0; if (gift >= 0) m.known[gift] = std::max(m.known[gift], power); m.strain = 0; m.blessed = 0; m.shining = 0; if (!child) m.spells.clear(); for (Spell& s : m.spells) s.skill *= 0.3f; auto mine = [&](const auto& x) { return x.soul == kPlayerSoul; };
    m.mages.erase(std::remove_if(m.mages.begin(), m.mages.end(), [&](const Mage& g) { return g.soul == soul; }), m.mages.end()); m.charges.erase(std::remove_if(m.charges.begin(), m.charges.end(), mine), m.charges.end()); m.exiles.erase(std::remove_if(m.exiles.begin(), m.exiles.end(), mine), m.exiles.end()); m.dread.erase(std::remove_if(m.dread.begin(), m.dread.end(), mine), m.dread.end()); for (Charge& q : m.charges) { if (q.soul == soul) q.soul = kPlayerSoul; if (q.accuser == soul) q.accuser = kPlayerSoul; } for (Dread& q : m.dread) if (q.soul == soul) q.soul = kPlayerSoul; for (Exile& q : m.exiles) if (q.soul == soul) { q.soul = kPlayerSoul; q.mark = -1; } for (Hex& q : m.hexes) if (q.by == kPlayerSoul) q.by = f.soul; }
  { Customs& k = *customs_; for (Oath& o : k.kin) { if (o.a == kPlayerSoul) o.a = f.soul; if (o.b == kPlayerSoul) o.b = f.soul; if (o.a == soul) o.a = kPlayerSoul; if (o.b == soul) o.b = kPlayerSoul; } for (float& x : k.knack) x *= child ? 0.4f : 0.1f; for (int32_t& x : k.entered) x = -1; for (int32_t& x : k.heard) x /= 3; k.shown = -1; }
  { Guilds& k = *guilds_; const HandMember* was_ = k.member(soul); const int hand = was_ ? static_cast<int>(was_->hand) : -1, rank = was_ ? was_->rank : 0; k.members.erase(std::remove_if(k.members.begin(), k.members.end(), [&](const HandMember& m) { return m.soul == soul; }), k.members.end());
    for (Job& j : k.jobs) if (j.state == JobState::Taken && (j.taker == kPlayerSoul || j.taker == soul)) { j.taker = -1; j.state = JobState::Open; }
    for (Job& j : k.jobs) if (j.target == soul || j.target == kPlayerSoul || j.client == soul) { k.purse[static_cast<int>(handOf(j.kind))] += j.pay; j.pay = 0; }
    k.jobs.erase(std::remove_if(k.jobs.begin(), k.jobs.end(), [&](const Job& j) { return j.target == soul || j.target == kPlayerSoul || j.client == soul || j.taker == kPlayerSoul || j.taker == soul; }), k.jobs.end());
    for (float& x : k.standing) x *= 0.4f;
    for (uint8_t& x : k.rank) x = 0;
    for (int32_t& x : k.mine) x = 0;
    if (hand >= 0) { k.rank[hand] = static_cast<uint8_t>(rank); k.standing[hand] = std::max(k.standing[hand], rank == 3 ? 72.0f : rank == 2 ? 40.0f : 10.0f); } }
  { Animals& k = *kept_; k.riding = -1; k.wooed.clear(); k.hatches = 0; for (Animal& a : k.list) { if (a.owner == soul) { a.owner = kPlayerSoul; a.with = false; } else if (a.owner == kPlayerSoul) { a.trust *= child ? 0.8f : 0.5f; a.grudge *= 0.3f; a.with = false; a.town = static_cast<int16_t>(H); } if (a.waits == kPlayerSoul) a.waits = f.soul; if (a.waits == soul) { a.waits = -1; a.owner = kPlayerSoul; } } }
  { Nearness& k = *near_; k.outings.clear(); k.told.clear(); k.hoped.clear(); k.notes.clear(); }  // what was said to one person is not said to the next
  if (omen_->soul == soul || omen_->soul == kPlayerSoul) { omen_->state = DogState::None; omen_->soul = -1; }
  { Vigil& k = *vigil_; const auto same = [&](int32_t s) { return s == soul; };
    k.strangers.clear(); k.friend_ = k.about = -1; k.willing.erase(std::remove_if(k.willing.begin(), k.willing.end(), same), k.willing.end()); if (k.gave == kPlayerSoul) k.gave = f.soul; if (k.gone == soul) k.gone = kPlayerSoul; if (k.gave == soul) k.gave = kPlayerSoul; }
  wilds_->craft *= child ? 0.4f : 0.15f; depths_->nerve *= 0.3f; wary_ = 0; w.dying = 0; w.how = DeathBy::Years; w.back = 0; w.backDay = -999; w.word.clear(); w.chosen = -1; w.line.push_back(f);
  { Past p; p.id = static_cast<int32_t>(history_->events.size()); p.kind = PastKind::Recent; p.year = static_cast<int16_t>(dateOf(now_).year); p.place = p.town = static_cast<int16_t>(T); p.weight = 2; p.house = c.P(old).house; p.rival = -1; p.soul = f.soul; p.text = dies ? was + " died in " + c.name_ + ", aged " + std::to_string(c.age(c.P(old))) + ", and " + f.heir + " carried on" : was + " handed everything to " + f.heir + " and sat down for the first time in years"; history_->events.push_back(p); }
  { const Id me = d.player_; if (d.P(me).household >= 0 && !d.P(me).family.empty()) d.happen(Ev::Settled, me, None, d.P(me).act.place, 2, 0); }
  return dies ? given + " is gone. You are " + f.heir + (stranger ? ", who had the name and got the letter." : ", and there is a great deal to do.") : "You are " + f.heir + " now. " + given + " is still there, at the table, telling you how it used to be done.";
}
bool Region::lifeSound() const { const Life& w = *life_; if (w.how >= DeathBy::Count || w.back < 0 || w.backDay < -999 || w.backDay > now_ / kDay || w.word.size() > 1000 || w.line.size() > 10000 || w.origin > Origin::Count || w.where < 0 || w.where >= size() || w.tie < -1 || (w.tie >= 0 && w.tie >> 20 >= size())) return false; for (const Forebear& f : w.line) if (f.town < 0 || f.town >= size() || f.soul < 0 || f.soul >> 20 != f.town || (f.soul & 0xfffff) >= static_cast<int32_t>(town(f.town).people_.size())) return false; for (const auto& t : towns_) { const Hearth& h = t->hearth_; if (h.missed < 0 || h.missed > 100 || h.shifts < 0 || h.shifts > 2 || h.byHand < 0 || h.byHand > 1000) return false; } return true; }

}  // namespace hz
