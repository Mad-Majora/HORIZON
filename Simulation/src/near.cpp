// Being close to people. See near.h.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string up(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string coin(float c) { const int n = static_cast<int>(c + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string put(std::string s, const std::string& n) { for (size_t k; (k = s.find('%')) != std::string::npos;) s.replace(k, 1, n); return s; }
void add(float& v, float by) { v = clampf(v + by, -100, 100); }

// ---------------------------------------------------------------- habits
// Chosen from who somebody is, and never saved. A trait of TraitCount asks for nothing.
struct Quirk { const char* text; int trait; float above; };   // above 0: at least this much; below 0: at most this much
const Quirk kQuirk[] = {
  {"Hums without noticing, and always the same tune", TraitCount, 0}, {"Counts stairs under their breath", Worry, 0.1f}, {"Never sits with their back to a door", Worry, 0.2f},
  {"Checks the latch twice, and then once more", Worry, 0.3f}, {"Talks to animals as if they were about to answer", Kindness, 0.1f}, {"Saves the crust for the birds", Kindness, 0.2f},
  {"Gives directions to people who haven't asked", Sociability, 0.1f}, {"Remembers everybody's birthday and mentions it early", Sociability, 0.25f}, {"Laughs before the end of their own jokes", Sociability, 0.2f},
  {"Leaves without saying goodbye", Sociability, -0.1f}, {"Answers questions a good while after they were asked", Sociability, -0.2f}, {"Writes lists, and then lists of the lists", Diligence, 0.2f},
  {"Is up before the baker and mentions it", Diligence, 0.3f}, {"Straightens things on other people's shelves", Diligence, 0.1f}, {"Is always about to fix the gate", Diligence, -0.1f},
  {"Can fall asleep anywhere, and does", Diligence, -0.2f}, {"Picks up odd stones and can say where each one is from", Openness, 0.1f}, {"Asks what words mean", Openness, 0.2f},
  {"Takes a different way home each time", Openness, 0.25f}, {"Has sat in the same seat for years and will wait for it", Openness, -0.1f}, {"Distrusts soup they did not see made", Openness, -0.25f},
  {"Pays back a borrowed egg with an egg", Honesty, 0.1f}, {"Cannot keep a straight face at cards", Honesty, 0.25f}, {"Tells the same story with a better ending each time", Honesty, -0.1f},
  {"Has never once admitted to being late", Honesty, -0.2f}, {"Practises their signature", Ambition, 0.15f}, {"Knows what everything cost", Ambition, 0.1f},
  {"Gives away the last one of anything", Ambition, -0.2f}, {"Climbs things that did not need climbing", Courage, 0.25f}, {"Says what the whole room is thinking", Courage, 0.15f},
  {"Steps over cracks in the paving", Courage, -0.1f}, {"Carries a lantern long before dusk", Courage, -0.2f}, {"Cracks their knuckles when somebody lies", TraitCount, 0},
  {"Salts food before tasting it", TraitCount, 0}, {"Whistles on the way home and stops at the door", TraitCount, 0}, {"Names their tools", TraitCount, 0},
  {"Wears the same scarf in every weather", TraitCount, 0}, {"Always has string", TraitCount, 0}, {"Taps the doorframe on the way out", TraitCount, 0}, {"Can't pass a puddle without looking in it", TraitCount, 0}};
constexpr int kQuirks = static_cast<int>(sizeof(kQuirk) / sizeof(kQuirk[0]));
const char* const kSmall[] = {"Walks on the edge of every wall", "Has a beetle, and it has a name", "Asks why, and then asks why again", "Collects buttons and will not say where from", "Is a horse for most of the morning", "Will only eat things that don't touch", "Knows one long word and uses it", "Hides when it is time to go home"};
bool fits(const Quirk& q, const Person& p) { return q.trait >= TraitCount || (q.above > 0 ? p.trait[q.trait] >= q.above : p.trait[q.trait] <= q.above); }

// ---------------------------------------------------------------- outings
struct OutingInfo { int hour, half; Act act; Why why; const char* name; };
const OutingInfo kOuting[kOutings] = {
  {18, 0, Act::Eat, Why::FamilySupper, "Supper"}, {19, 30, Act::Drink, Why::Friend, "A drink"}, {16, 0, Act::Hobby, Why::Friend, "An hour"}, {17, 0, Act::Stroll, Why::Friend, "A walk"},
  {19, 0, Act::Visit, Why::Friend, "Sitting up"}, {10, 0, Act::Mourn, Why::Grief, "A visit to the grave"}, {16, 0, Act::Childcare, Why::Friend, "A lesson"}, {8, 0, Act::Work, Why::Shift, "A morning's work"}};
const OutingInfo& info(OutingKind k) { return kOuting[ix(clampi(static_cast<int>(k), 0, kOutings - 1))]; }
int startOf(OutingKind k, Hobby h) { return k == OutingKind::Hobby && h == Hobby::Stargazing ? hm(21) : k == OutingKind::Hobby && (h == Hobby::Dice || h == Hobby::Fiddle || h == Hobby::Singing) ? hm(19) : hm(info(k).hour, info(k).half); }
PlaceKind groundFor(Hobby h) {
  switch (h) {
    case Hobby::Fishing: return PlaceKind::Riverbank; case Hobby::Reading: return PlaceKind::School; case Hobby::Stargazing: case Hobby::Sketching: return PlaceKind::Meadow;
    case Hobby::Foraging: return PlaceKind::Woods; case Hobby::Fiddle: case Hobby::Dice: case Hobby::Singing: return PlaceKind::Tavern; default: return PlaceKind::House;
  }
}
constexpr Minute kGrace = 75;                       // how late somebody can be and still be forgiven
constexpr int kOpen = 3;                            // as many invitations as anybody can think about at once

// ---------------------------------------------------------------- secrets
// How much somebody has to trust you first.
constexpr float kDepth[static_cast<int>(SecretKind::Count)] = {82, 64, 56, 66, 58, 60, 44, 50, 42, 34};
struct Truth { const char* text; int trait; float above; };
const Truth kTruth[] = {
  {"\"I lost my place in a song once, in front of everybody, years ago. I still think about it most nights. Nobody else remembers. I checked.\"", TraitCount, 0},
  {"\"When I was small I broke the bell-rope at the temple, and another child took the blame. I never said. They'd laugh now. I still wouldn't.\"", TraitCount, 0},
  {"\"I talk as if I know what I'm doing. I've been waiting for years for somebody to notice I don't.\"", Ambition, 0},
  {"\"I'm frightened of the water. Everybody thinks I just don't care for swimming.\"", Worry, 0},
  {"\"I keep a bag packed under the bed. I'm not going anywhere. I only like to know it's there.\"", Openness, 0},
  {"\"I told everyone I made my mother's recipe the way she did. I made it up. She never wrote it down, and I never asked her.\"", Honesty, -0.01f},
  {"\"I cry at weddings because I'm jealous. There. That's the whole of it.\"", TraitCount, 0},
  {"\"I've never been sure I'm kind. I think I may only be polite. It's not the same.\"", Kindness, 0.01f},
  {"\"People say I'm brave. I was only ever more afraid of being seen to run.\"", Courage, 0.1f},
  {"\"Some days I don't say one word I mean until the evening. You get used to it. I don't like that I got used to it.\"", Sociability, -0.01f},
  {"\"I found a purse on the road when I was young, and I knew whose it was. I spent it on a coat. It was a very good coat. I've never been warm in it.\"", TraitCount, 0},
  {"\"I can't tell some people apart. I've known them for years. I go by the boots.\"", TraitCount, 0},
  {"\"I read the last page first. I can't bear not to know. I've never told anybody how anything ends, though, so I think that's fair.\"", Worry, 0},
  {"\"I was asked to leave once, somewhere else, before all this. I was in the wrong. I tell it the other way round.\"", Honesty, -0.01f},
  {"\"I taste things in the shop and put them back. Not often. Often enough.\"", Honesty, -0.01f},
  {"\"I gave something up for somebody who never noticed. I'd do it again. I'd mention it this time.\"", Kindness, 0.01f},
  {"\"I do the same work twice, some days, because I'd sooner do that than go home and be asked how it went.\"", Diligence, 0.01f},
  {"\"I've finished about a third of the things I've started. I've a cupboard. Nobody's allowed in the cupboard.\"", Diligence, -0.01f},
  {"\"I talk to them, you know. The ones who've gone. Not at the grave. Mostly while I'm peeling things.\"", TraitCount, 0},
  {"\"I let people think I don't hear well. You'd be surprised what gets said.\"", TraitCount, 0},
  {"\"I practised being angry in the mirror before I asked for what I was owed. Then I said please.\"", Courage, -0.01f},
  {"\"I want to win. At everything. At carrying the shopping. I can't tell you how tiring it is.\"", Ambition, 0.01f},
  {"\"I've a good thing said about me written down, folded very small. I won't say who said it. They wouldn't remember.\"", TraitCount, 0}};
constexpr int kTruths = static_cast<int>(sizeof(kTruth) / sizeof(kTruth[0]));
}  // namespace

std::string Town::quirk(const Person& p, int which) const {
  const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 7919u + 41u);
  if (age(p) < 14) return which ? std::string() : kSmall[s % 8];
  int seen = 0; for (int k = 0; k < kQuirks; ++k) { const Quirk& q = kQuirk[(s % kQuirks + static_cast<uint64_t>(k) * 7u) % kQuirks]; if (fits(q, p) && seen++ == which) return q.text; } return "";  // 7 and the number of quirks share no factor, so each is tried once
}

// ---------------------------------------------------------------- the region's side of it
struct Confidant {
  Region& r; Nearness& w; Rng d{1};
  explicit Confidant(Region& region) : r(region), w(*region.near_) { d.s = w.dice; }
  ~Confidant() { w.dice = d.s; }
  Confidant(const Confidant&) = delete;
  Confidant& operator=(const Confidant&) = delete;

  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  void note(const std::string& t) { w.notes.push_back({today(), t}); if (w.notes.size() > 40) w.notes.erase(w.notes.begin()); }
  Outing* outing(int32_t id) { for (Outing& o : w.outings) if (o.id == id) return &o; return nullptr; }
  static bool about(const Town& c, Id i) { if (i < 0) return false; const Person& p = c.P(i); return c.resident(p) && p.jailUntilDay <= c.today(); }
  static bool able(const Town& c, Id i) { return about(c, i) && c.P(i).illness < 0.5f && c.P(i).injury < 0.7f; }
  static Id home(const Town& c, const Person& p) { const Id h = p.household >= 0 ? c.houseOf(p).home : None; return h >= 0 && c.L(h).usable() ? h : None; }
  static Id spot(const Town& c, const Person& p, OutingKind k) {
    switch (k) {
      case OutingKind::Drink: return c.findPlace(PlaceKind::Tavern, None);
      case OutingKind::Walk: return c.findPlace(PlaceKind::Riverbank, None) >= 0 ? c.findPlace(PlaceKind::Riverbank, None) : c.findPlace(PlaceKind::Square, None);
      case OutingKind::Grave: return c.findPlace(PlaceKind::Graveyard, None);
      case OutingKind::Work: return p.business < 0 ? None : c.B(p.business).workplace >= 0 ? c.B(p.business).workplace : c.B(p.business).place;
      case OutingKind::Hobby: { const PlaceKind g = groundFor(p.hobby); if (g == PlaceKind::House) return home(c, p); const Id at = c.findPlace(g, None); return at >= 0 ? at : c.findPlace(PlaceKind::Square, None); }
      default: return home(c, p);
    }
  }
  // The next time it could be that kind of occasion, at least four hours from now.
  Minute slot(const Person& p, OutingKind k, int days) const { Minute t = r.now_ - r.now_ % kDay + days * static_cast<Minute>(kDay) + startOf(k, p.hobby); while (t < r.now_ + hm(4)) t += kDay; return t; }
  bool taken(Minute t) const { for (const Outing& o : w.outings) if ((o.state == OutingState::Asked || o.state == OutingState::Agreed) && std::abs(o.when - t) < hm(3)) return true; return false; }

  // What they would really want company for, the most pressing first.
  bool wish(const Town& c, const Person& p, Outing& o) {
    const Id own = home(c, p); const int day = c.today();
    if (own >= 0) for (Id i : c.houseOf(p).members) if (i != p.id && !c.P(i).player && c.P(i).alive && c.P(i).inTown && c.P(i).illness > 0.3f) { o.kind = OutingKind::SitWith; o.other = i; o.when = slot(p, o.kind, 0); return true; }
    const Rel* lost = nullptr; for (const Rel& l : p.rels) if (const Person& q = c.P(l.other); !q.alive && !q.player && day - q.deathDay > 12 && day - q.deathDay < 120 && l.affection > 40 && (!lost || l.affection > lost->affection)) lost = &l;
    if (lost && d.chance(0.5f)) { o.kind = OutingKind::Grave; o.other = lost->other; o.when = slot(p, o.kind, 1); return true; }
    const Person& me = c.P(c.player_); const int trade = me.business >= 0 ? static_cast<int>(c.B(me.business).kind) : -1;
    if (trade >= 0 && me.skill[trade] > 30 && own >= 0 && d.chance(0.5f)) for (Id i : p.children) if (c.P(i).household == p.household && about(c, i) && c.age(c.P(i)) >= 8 && c.age(c.P(i)) < 16) { o.kind = OutingKind::Lesson; o.other = i; o.when = slot(p, o.kind, 1); return true; }
    if (p.business >= 0 && c.B(p.business).owner == p.id && !c.B(p.business).civic && c.B(p.business).open && static_cast<int>(c.B(p.business).staff.size()) < c.B(p.business).slots && d.chance(0.5f)) { o.kind = OutingKind::Work; o.when = slot(p, o.kind, 1); return true; }
    const int pick = d.below(4), ahead = d.below(3); o.kind = pick == 0 && own >= 0 ? OutingKind::Supper : pick == 1 ? OutingKind::Drink : pick == 2 ? OutingKind::Hobby : own >= 0 && p.trait[Kindness] > 0 ? OutingKind::Supper : OutingKind::Walk;
    o.when = slot(p, o.kind, ahead); return true;
  }
  void invite() {
    if (r.player_ < 0 || r.outside_) return;
    const Town& c = r.at(r.player_); if (c.outcast() || c.P(c.player_).jailUntilDay > today()) return;
    int open = 0; for (const Outing& o : w.outings) open += o.state == OutingState::Asked || o.state == OutingState::Agreed;
    for (const Person& p : c.people_) {
      if (open >= kOpen) break;
      if (!able(c, p.id) || c.age(p) < 16 || p.household < 0 || p.household == c.P(c.player_).household) continue;
      const Rel* l = c.findRel(p.id, c.player_); if (!l || l->affection < 30 || l->familiarity < 18) continue;
      bool lately = false; for (const Outing& o : w.outings) lately = lately || (o.town == r.player_ && o.who == p.id && today() - o.asked < (o.state == OutingState::Missed ? 30 : 9)); if (lately) continue;
      if (!d.chance((0.05f + l->affection * 0.0012f) * (1 + 0.5f * p.trait[Sociability]))) continue;
      Outing o; o.town = static_cast<int16_t>(r.player_); o.who = p.id; o.asked = today(); if (!wish(c, p, o)) continue;
      o.place = spot(c, p, o.kind); if (o.place < 0 || taken(o.when)) continue;
      o.id = w.next++; w.outings.push_back(o); ++open;
    }
  }
  // What goes wrong, and whose fault it was.
  void overdue() {
    for (Outing& o : w.outings) {
      if (o.state != OutingState::Asked && o.state != OutingState::Agreed) continue;
      Town& c = r.at(o.town); const bool there = able(c, o.who) && c.player_ >= 0;
      if (!there) { if (o.state == OutingState::Agreed) note(c.P(o.who).given + " could not come after all. It was nobody's fault."); o.state = OutingState::Lapsed; continue; }
      if (r.now_ <= o.when + kGrace) continue;
      if (o.state == OutingState::Asked || c.P(c.player_).jailUntilDay > today()) { o.state = OutingState::Lapsed; continue; }
      o.state = OutingState::Missed; const Person& p = c.P(o.who); Rel& l = c.rel(o.who, c.player_); const float sore = 1 + 0.4f * p.trait[Worry] - 0.3f * p.trait[Kindness] + (o.kind == OutingKind::Grave || o.kind == OutingKind::SitWith ? 0.8f : 0.0f);
      add(l.affection, -7 * sore); add(l.trust, -11 * sore); c.P(o.who).mood = clampf(c.P(o.who).mood - 8, -100, 100);
      note(o.kind == OutingKind::Supper ? p.given + " laid a place for you, and took it up again." : p.given + " waited for you, and you didn't come.");
    }
    w.outings.erase(std::remove_if(w.outings.begin(), w.outings.end(), [&](const Outing& o) { return o.state > OutingState::Agreed && today() - o.asked > 60; }), w.outings.end());
  }

  // ---- secrets
  static const Case* caseOf(const Region& r, int t, int32_t event) { for (const Case& k : r.justice_->list) if (k.town == t && k.event == event) return &k; return nullptr; }
  bool heard(int32_t soul, SecretKind k, int32_t ref) const { for (const Confidence& q : w.told) if (q.soul == soul && q.kind == k && (k >= SecretKind::Gift && k <= SecretKind::Hand ? true : q.ref == ref)) return true; return false; }
  // Everything true that they have not told the player, the gravest first.
  std::vector<Confidence> hidden(int t, const Person& p) const {
    std::vector<Confidence> out; const Town& c = r.town(t); const std::string place = c.name();
    auto keep = [&](SecretKind k, int32_t ref, std::string text) { if (heard(p.soul, k, ref)) return; Confidence q; q.town = static_cast<int16_t>(t); q.soul = p.soul; q.kind = k; q.ref = ref; q.text = std::move(text); out.push_back(std::move(q)); };
    for (size_t i = c.events_.size(); i-- > 0;) {
      const Event& e = c.events_[i]; if (e.a != p.id || e.origin >= 0 || e.b == c.player_ || (e.kind != Ev::Murdered && e.kind != Ev::Theft)) continue;
      const Case* k = caseOf(r, t, e.id); if (k && k->suspect == p.id && k->stage != CaseStage::Open) continue;  // everybody knows
      const std::string other = k && k->wrong && k->suspect >= 0 ? " They punished " + c.P(k->suspect).given + " for it. I watched." : "";
      if (e.kind == Ev::Murdered) keep(SecretKind::Killing, e.id, "\"It was me. " + (e.b >= 0 ? c.fullName(e.b) : std::string("The one they found")) + ". I've said it now." + other + " I don't know what you do with a thing like that.\"");
      else keep(SecretKind::Stealing, e.id, "\"The money that went from " + (e.place >= 0 ? c.L(e.place).name : std::string("the shop")) + ". That was me. We had nothing, and then we had something, and I've not enjoyed a coin of it." + other + "\"");
    }
    if (const Mage* g = r.magic_->find(p.soul); g && g->renown != Renown::Known) keep(SecretKind::Gift, static_cast<int32_t>(g->school), "They look at the door, and then hold out a hand, and for a moment something is there that should not be. \"Nobody knows,\" they say. \"You do, now.\"");
    if (lore::isDevil(p.god)) keep(SecretKind::Devil, p.god, "\"The lamp in my window is for " + std::string(lore::godName(lore::mirrorOf(p.god))) + ". It's what people expect to see. It isn't who I talk to. I talk to " + lore::godName(p.god) + ", and I get better manners there than you'd think.\"");
    if (p.faction >= 0 && r.powers_->list[ix(p.faction)].kind == PowerKind::Outlaw) keep(SecretKind::Outlaw, p.faction, "\"You've heard of " + r.powers_->list[ix(p.faction)].name + ". Everybody has. Well, you've also been drinking with one.\"");
    if (const HandMember* m = r.guilds_->member(p.soul); m && hiddenHand(m->hand)) keep(SecretKind::Hand, static_cast<int32_t>(m->hand), std::string("\"I don't only do what it says over the door. I'm ") + handName(m->hand) + "'s. If you ever need something done that can't be asked for out loud, you know somebody. If you ever say so, you don't.\"");
    const Rel* love = nullptr; const Rel* owes = nullptr; const bool odd = mix64(static_cast<uint64_t>(p.soul) * 271u) % 2;
    for (const Rel& l : p.rels) { if (l.other == c.player_ || !c.P(l.other).alive || !c.P(l.other).inTown) continue; if (l.attraction > 24 && l.other != p.partner && c.resident(c.P(l.other)) && c.age(c.P(l.other)) >= 18 && (!love || l.attraction > love->attraction)) love = &l; if (l.debt > 15 && (!owes || l.debt > owes->debt)) owes = &l; }
    if (c.age(p) >= 18) {
      if (love) keep(SecretKind::Love, c.P(love->other).soul, "\"It's " + c.P(love->other).given + ". It's been " + c.P(love->other).given + " for a while. " + (p.partner >= 0 ? "I know. I know what I've got at home. I'm not going to do anything. I just wanted to say it once to somebody.\"" : std::string(odd ? "They held a door for me. That was it. That was the whole thing. A door.\"" : "I've thought of four things to say to them and every one of them is about the weather.\"")));
      if (p.partner >= 0 && c.P(p.partner).alive && !c.P(p.partner).player) if (const Rel* l = c.findRel(p.id, p.partner); l && l->affection < 5) keep(SecretKind::Marriage, c.P(p.partner).soul, odd ? "\"We married, " + c.P(p.partner).given + " and I, because everybody had already bought the hats. Nobody's done anything wrong. I'd almost like it better if they had.\"" : "\"" + c.P(p.partner).given + " and I are very good at being seen together. Ask me when we last talked about anything but the roof.\"");
      if (owes) keep(SecretKind::Debt, c.P(owes->other).soul, "\"I owe " + c.P(owes->other).given + " " + coin(owes->debt) + (odd ? ". They've never mentioned it. I wish they'd mention it. They just ask how I am.\"" : ". I cross the square when I see them coming. I'm too old to be crossing squares.\""));
    }
    if (c.age(p) >= 16) { int small = 0; const int k = static_cast<int>(mix64(static_cast<uint64_t>(p.soul) * 613u + 7u) % kTruths); for (int i = 0; i < kTruths; ++i) { const int j = (k + i * 5) % kTruths; const Truth& q = kTruth[j]; if (q.trait >= TraitCount || (q.above >= 0 ? p.trait[q.trait] >= q.above : p.trait[q.trait] <= q.above)) { keep(SecretKind::Small, j, q.text); if (++small == 2) break; } } }
    return out;
  }
  static float ease(const Person& p, const Rel& l) { return l.trust * 0.7f + l.affection * 0.5f + p.trait[Honesty] * 8 - p.trait[Worry] * 6; }  // how safe they feel
  // One thing, if they trust the player with any. 0: nothing to tell, 1: told, 2: not yet.
  int open(int t, Id who, std::string& text) {
    const Town& c = r.town(t); const Person& p = c.P(who); const Rel* l = c.findRel(who, c.player_); if (!l) return 0;
    const std::vector<Confidence> all = hidden(t, p); if (all.empty()) return 0;
    for (const Confidence& q : all) if (ease(p, *l) >= kDepth[static_cast<int>(q.kind)]) { Confidence k = q; k.day = today(); text = k.text; w.told.push_back(std::move(k)); Rel& x = r.at(t).rel(who, c.player_); add(x.trust, 4); x.familiarity = clampf(x.familiarity + 8, 0, 100); return 1; }
    return 2;
  }
  void whispers() {
    for (Confidence& q : w.told) {
      const int t = r.homeOf(q.soul); if (t < 0 || t >= r.size()) continue; Town& c = r.at(t); const Id who = c.localOf(q.soul), me = c.player_; if (who < 0 || me < 0 || !c.P(who).alive) continue;
      if (q.state == SecretState::Told && q.due > 0 && today() >= q.due) { q.state = SecretState::Found; q.due = today(); Rel& l = c.rel(who, me); add(l.affection, -35 + 10 * c.P(who).trait[Kindness]); add(l.trust, -60); note(c.P(who).given + " has found out that you repeated what you were told."); }
      else if (q.state == SecretState::Kept && today() - q.day >= 42) { q.state = SecretState::Proven; q.due = today(); Rel& l = c.rel(who, me); add(l.affection, 5); add(l.trust, 10); }
    }
    if (w.told.size() > 200) w.told.erase(w.told.begin(), w.told.begin() + 50);
  }

  // ---- hopes
  void hopes() {
    for (Hoped& h : w.hoped) {
      const int t = r.homeOf(h.soul); if (t < 0 || t >= r.size()) continue; Town& c = r.at(t); const Id who = c.localOf(h.soul); if (who < 0 || !c.P(who).alive) continue; const Person& p = c.P(who);
      if (h.letter > 0) { if (today() < h.letter) continue; if (t != r.player_) { note("A letter from " + p.given + ", from " + c.name() + ". \"" + (p.mood > 0 ? "It isn't like I thought. It's better in the mornings and worse at night. I wouldn't come back for anything. Come and see me.\"" : "It rains here too. I don't know what I thought. But I know now, and I'd never have known. Thank you. Write back.\"")); } h.soul = -1; continue; }
      for (size_t i = c.events_.size(); i-- > 0;) { const Event& e = c.events_[i]; if (e.t < r.now_ - 2 * static_cast<Minute>(kDay)) break; if (e.kind != Ev::DreamCameTrue || e.a != who || static_cast<int>(e.amount) != static_cast<int>(h.dream)) continue;
        if (c.player_ >= 0) { Rel& l = c.rel(who, c.player_); add(l.affection, 22); add(l.trust, 18); add(l.respect, 15); }
        static const char* const how[] = {"% has their own name over a door, and tells everybody who walks in that you saw it first.", "% has somebody to come home to. You are blamed for it, warmly and in public.", "% has a full table and no sleep, and has never looked so tired or so pleased.", "% is the one people send their apprentices to now. Somebody has to have believed it first, they say, and look at you.", "% has more money than they know what to do with, and remembers who was there when they had none.", "% has gone to see it all.", "People stand a little straighter when % walks in. They know who began it.", "% has the quiet they wanted. They say you can have some whenever you like."};
        note(put(how[clampi(static_cast<int>(h.dream), 0, 7)], h.name)); h.soul = -1; break; }
    }
    w.hoped.erase(std::remove_if(w.hoped.begin(), w.hoped.end(), [&](const Hoped& h) { return h.soul < 0 || today() - h.day > 3 * kDaysPerYear; }), w.hoped.end());
  }
};

void Region::openNear(uint64_t seed) { near_ = std::make_unique<Nearness>(); near_->dice = mix64(seed ^ 0x4e454152ULL); for (auto& t : towns_) t->near_ = near_.get(); }
void Region::neighbourly(int hour) { Confidant c(*this); c.overdue(); if (hour == 7) c.invite(); if (hour == 9) c.whispers(); if (hour == 6) c.hopes(); }

// ---------------------------------------------------------------- what the player can do

static std::string clockOn(Minute now, Minute t) { const int d = static_cast<int>(t / kDay - now / kDay); return (d <= 0 ? "today" : d == 1 ? "tomorrow" : "in " + std::to_string(d) + " days") + std::string(" at ") + clockText(static_cast<int>(t % kDay)); }

std::string Region::outingText(int32_t id) const {
  const Outing* o = near_->find(id); if (!o) return ""; const Town& c = town(o->town); const Person& p = c.P(o->who); const std::string n = c.fullName(o->who), x = o->other >= 0 ? c.P(o->other).given : ""; std::string t;
  switch (o->kind) {
    case OutingKind::Supper: t = o->place == c.playerHome() ? n + " is coming to you for supper" : "Supper with " + n + ", at their table"; break;
    case OutingKind::Drink: t = "A drink with " + n + ", at " + c.L(o->place).name; break;
    case OutingKind::Hobby: t = up(hobbyName(p.hobby)) + " with " + n; break;
    case OutingKind::Walk: t = "A walk with " + n + ", by the water"; break;
    case OutingKind::SitWith: t = n + " asks if you would sit up with " + x + ", who is ill"; break;
    case OutingKind::Grave: t = n + " is going to " + x + "'s grave, and would rather not go alone"; break;
    case OutingKind::Lesson: t = n + " asks if you would show " + x + " something of your trade"; break;
    default: t = n + " is short of hands, and asks for a morning of your time"; break;
  }
  return t + ", " + clockOn(now_, o->when) + ".";
}

std::vector<int32_t> Region::outingsOpen() const {
  std::vector<int32_t> out; for (const Outing& o : near_->outings) if (o.state == OutingState::Asked || o.state == OutingState::Agreed) out.push_back(o.id);
  std::sort(out.begin(), out.end(), [&](int32_t a, int32_t b) { const Minute x = near_->find(a)->when, y = near_->find(b)->when; return x != y ? x < y : a < b; }); return out;
}

DeedResult Region::answerOuting(int32_t id, bool yes) {
  sync(); Confidant w(*this); Outing* o = w.outing(id); if (!o || o->state > OutingState::Agreed) return {false, "That is over."};
  Town& c = at(o->town); const std::string n = c.P(o->who).given; if (c.player_ < 0) return {false, ""};
  if (yes) { if (o->state == OutingState::Agreed) return {false, "You have said you will."}; o->state = OutingState::Agreed; add(c.rel(o->who, c.player_).affection, 1.5f); return {true, n + " is pleased. They will be expecting you " + clockOn(now_, o->when) + "."}; }
  const bool was = o->state == OutingState::Agreed; const bool late = was && o->when - now_ < hm(3); o->state = OutingState::Refused; Rel& l = c.rel(o->who, c.player_); add(l.affection, late ? -4.0f : was ? -2.0f : -1.0f); if (was) add(l.trust, late ? -4.0f : -1.0f);
  return {true, late ? "You send word, late. " + n + " says it doesn't matter, which means it does." : "You send word that you can't. " + n + " says another time, then."};
}

std::string Region::outingRefusal(int32_t id) const {
  const Outing* o = near_->find(id); if (!o || o->state > OutingState::Agreed || now_ > o->when + kGrace) return "That is over.";
  if (player_ != o->town || outside_ || depths_->inside >= 0) return "You would have to be in " + town(o->town).name() + ".";
  if (o->when - now_ > hm(5)) return "It is too early. It is " + clockOn(now_, o->when) + ".";
  const Town& c = town(player_); if (c.P(c.player_).jailUntilDay > c.today()) return "You are locked up.";
  return Confidant::able(c, o->who) ? "" : c.P(o->who).given + " can't.";
}

DeedResult Region::keepOuting(int32_t id) {
  sync(); if (const std::string no = outingRefusal(id); !no.empty()) return {false, no};
  const int T = player_; Outing o = *near_->find(id); for (Outing& q : near_->outings) if (q.id == id) q.state = OutingState::Agreed;  // going is as good as saying yes
  if (now_ < o.when - 20) advance(static_cast<int>(o.when - 20 - now_));
  const auto still = [&] { const Outing* q = near_->find(id); return player_ == T && !outside_ && q && q->state == OutingState::Agreed && Confidant::able(town(T), o.who) && town(T).L(o.place).built; };
  const std::string n = town(T).P(o.who).given; if (!still()) return {false, "Something happened before you could go. " + n + " will understand."};
  const int long_ = o.kind == OutingKind::SitWith ? 180 : o.kind == OutingKind::Work ? 200 : 90;
  std::vector<Id> with{o.who}; if (o.kind == OutingKind::Supper && o.place != town(T).playerHome()) for (Id i : town(T).houseOf(town(T).P(o.who)).members) if (i != o.who && !town(T).P(i).player && Confidant::able(town(T), i)) with.push_back(i);
  if (o.kind == OutingKind::Lesson && Confidant::able(town(T), o.other)) with.push_back(o.other);
  { Town& c = at(T); for (Id i : with) { Person& p = c.P(i); const OutingInfo& k = info(o.kind); c.begin(p, {i == o.other && o.kind == OutingKind::Lesson ? Act::School : k.act, k.why, o.place, i == o.who ? c.player_ : None, Good::Bread, 0}, long_ + 20); } }
  { Town& c = at(T); int walk = 0; for (Id i : with) walk = std::max(walk, static_cast<int>(c.P(i).arriveT - now_)); const bool got = c.P(c.player_).act.place == o.place || (c.placed_ ? c.placePlayer(o.place) : c.goTo(o.place).ok); if (!got) return {false, "You can't get there."}; sync(); const int rest = std::max(walk, static_cast<int>(o.when - now_)); if (rest > 0) advance(std::min(rest, 60)); }
  if (!still()) return {false, "Something happened before you could sit down. " + n + " will understand."};
  Town& c = at(T); Person& p = c.P(o.who); Person& me = c.P(c.player_); const std::string x = o.other >= 0 ? c.P(o.other).given : ""; const bool late = now_ > o.when + 25; std::string t = late ? "You are late, and they have saved you a place anyway. " : "";
  int before = 0; for (const Outing& q : near_->outings) before += q.town == T && q.who == o.who && q.state == OutingState::Kept;
  const std::string habit = before < 2 ? c.quirk(p, before) : ""; int table = 0; std::string names; for (Id i : with) if (i != o.who && c.awakeHere(c.P(i), o.place)) { ++table; names += (names.empty() ? "" : ", ") + c.P(i).given; }
  float warm = 1;
  switch (o.kind) {
    case OutingKind::Supper: {
      const bool host = o.place == c.playerHome(); const bool thin = c.houseOf(host ? me : p).coin < 25; me.food = std::max(me.food, 88.0f); p.food = std::max(p.food, 88.0f);
      t += host ? n + " comes to the door with something wrapped in a cloth, and asks where you keep the plates. " : table ? "There are " + std::to_string(table + 2) + " of you at the table: " + n + ", " + names + " and you. " : "It is only the two of you, and " + n + " has cooked for five. ";
      t += thin && !host ? "There isn't much, and they give you the good piece, and watch to see that you eat it." : p.mood < -15 ? "They are quieter than usual. They tell you why, around the second bowl." : o.id % 3 == 0 ? "Nobody gets up when the food is gone." : o.id % 3 == 1 ? "There is an argument about whether it was better last time. It is taken to a vote." : "You are sent home with the rest of it in a bowl, so that you will have to bring back the bowl."; warm = 1.2f; break; }
    case OutingKind::Drink: t += "You find the corner table. " + (p.mood < -15 ? n + " drinks the first one quickly and the second one slowly, and by the third is nearly themselves." : o.id % 3 == 0 ? n + " tells you something you are not to repeat, and then tells the barman too." : o.id % 3 == 1 ? n + " knows everybody who comes in, and what is wrong with each of them, and waves." : "You mean to have one. " + n + " means to have one. It gets dark."); break;
    case OutingKind::Hobby: {
      static const char* const what[] = {"Neither of you catches anything. % says the fish are early this year, or late.", "% reads you the best page, and then the one before it, so that you'll see why.", "You are given the worst of the weeding, and told you are doing it wrong, kindly.", "% plays the slow one you like, and gets the hard part right, and pretends that always happens.", "% gives you a knife and a piece of lime wood. You make a duck. It is agreed to be a duck.", "% shows you which one is moving. You look for a long time before you see it.", "% wins, and wins, and then lets you win, and is a very poor actor.", "% draws you without saying so. It is not flattering. It is exactly you.", "% finds the good mushrooms and shows you the bad ones, and makes you say which is which twice.", "% teaches you the low part. It goes wrong in the middle and you both keep going."};
      t += put(what[clampi(static_cast<int>(p.hobby), 0, 9)], n); warm = 1.1f; break; }
    case OutingKind::Walk: t += "You go as far as the bend and sit on the wall. " + (p.trait[Sociability] < -0.1f ? n + " says perhaps ten words, and you remember all of them." : o.id % 2 ? n + " talks the whole way there, and is quiet the whole way back." : n + " throws stones at the water and gets better at it, and wants it known."); break;
    case OutingKind::SitWith: if (Person& s = c.P(o.other); s.alive) { s.illness = std::max(0.02f, s.illness - 0.12f); s.social = clampf(s.social + 30, 0, 100); Rel& l = c.rel(o.other, c.player_); add(l.affection, 8); l.familiarity = clampf(l.familiarity + 8, 0, 100); }
      t += "You sit with " + x + " while " + n + " sleeps in a chair for the first time in days. Somewhere in the night the breathing gets easier."; p.rest = clampf(p.rest + 25, 0, 100); warm = 2; break;
    case OutingKind::Grave: t += n + " talks to " + x + " for a while, as if you weren't there, and then tells you about them, as if they were. On the way home you are asked to remember one thing, and you say you will."; p.mood = clampf(p.mood + 12, -100, 100); warm = 1.8f; break;
    case OutingKind::Lesson: { const int k = me.business >= 0 ? static_cast<int>(c.B(me.business).kind) : -1; Person& s = c.P(o.other); if (k >= 0 && k < kBizKinds) s.skill[k] = clampf(s.skill[k] + 5, 0, 100); add(c.rel(o.other, c.player_).affection, 10); c.rel(o.other, c.player_).familiarity = clampf(c.rel(o.other, c.player_).familiarity + 12, 0, 100);
      t += s.trait[Diligence] > 0 ? x + " does it again and again until it is right, and then once more to show you." : x + " is bored for an hour, and then gets one thing exactly right, and looks at their own hands."; warm = 1.4f; break; }
    default: { if (p.business >= 0) { Business& b = c.B(p.business); b.hoursToday += 4; const float pay = std::min(8.0f, b.coin * 0.1f); b.coin -= pay; c.houseOf(me).coin += pay; t += "You work the morning beside " + n + ". It gets done. " + (pay >= 1 ? "You are given " + coin(pay) + ", and told not to argue." : "There is no money in it, and you both know it."); } else t += "There is nothing left to do by the time you get there, so you sit on the step."; add(c.rel(o.who, c.player_).respect, 8); break; }
  }
  if (o.kind != OutingKind::SitWith && o.kind != OutingKind::Grave && !habit.empty()) t += " You notice something you hadn't before: " + [&] { std::string h = habit; h[0] = static_cast<char>(h[0] + 32); return h; }() + ". That is " + n + " all over.";
  Rel& l = c.rel(o.who, c.player_); const float gain = warm * (late ? 0.7f : 1.0f); add(l.affection, 7 * gain * (1 - std::max(0.0f, l.affection) * 0.006f)); add(l.trust, 8 * gain * (1 - std::max(0.0f, l.trust) * 0.006f)); l.familiarity = clampf(l.familiarity + 10, 0, 100); l.lastMetDay = c.today();
  { Rel& b = c.rel(c.player_, o.who); add(b.affection, 5); add(b.trust, 4); b.familiarity = clampf(b.familiarity + 10, 0, 100); }
  for (Id i : with) if (i != o.who && i != o.other && c.age(c.P(i)) >= 4) { Rel& q = c.rel(i, c.player_); add(q.affection, 3); q.familiarity = clampf(q.familiarity + 8, 0, 100); }
  p.social = clampf(p.social + 30, 0, 100); p.joy = clampf(p.joy + 18, 0, 100); me.social = clampf(me.social + 30, 0, 100); me.joy = clampf(me.joy + 15, 0, 100);
  { Confidant w(*this); if (Outing* q = w.outing(id)) q->state = OutingState::Kept; std::string more; if (o.kind != OutingKind::SitWith && o.kind != OutingKind::Lesson && w.d.chance(0.45f) && w.open(T, o.who, more) == 1) t += "\n\nWhen it is late enough, " + n + " tells you something. " + more; }
  advance(long_); return {true, t};
}

std::string Region::alongRefusal(Id who, OutingKind k) const {
  if (player_ < 0 || outside_ || depths_->inside >= 0) return "You would have to be in town.";
  const Town& c = town(player_); if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_) return "They are not here."; const Person& p = c.P(who);
  if (k != OutingKind::Supper && k != OutingKind::Drink && k != OutingKind::Hobby && k != OutingKind::Walk) return "That isn't something you ask for.";
  if (!Confidant::able(c, who) || c.age(p) < 16) return p.given + " can't.";
  if (p.household == c.P(c.player_).household) return "You live with them.";
  if (k == OutingKind::Supper && c.playerHome() < 0) return "You have no table to ask them to.";
  if (k != OutingKind::Supper && Confidant::spot(c, p, k) < 0) return "There is nowhere to go.";
  int open = 0; for (const Outing& o : near_->outings) if (o.state == OutingState::Asked || o.state == OutingState::Agreed) { ++open; if (o.town == player_ && o.who == who) return "You have something arranged already."; } return open >= kOpen + 3 ? "You have promised enough evenings already." : "";
}

DeedResult Region::askAlong(Id who, OutingKind k) {
  sync(); if (const std::string no = alongRefusal(who, k); !no.empty()) return {false, no}; const int T = player_;
  { Town& c = at(T); const DeedResult near = c.approach(who); if (!near.ok) return near; } sync(); Town& c = at(T); const Person& p = c.P(who); const std::string n = p.given; if (c.asleep(p)) return {false, n + " is asleep."};
  const Rel* l = c.findRel(who, c.player_); const float like = l ? l->affection : 0.0f, need = k == OutingKind::Supper ? 18.0f : 10.0f - p.trait[Sociability] * 6; c.advance(3);
  for (const Outing& o : near_->outings) if (o.town == T && o.who == who && o.state == OutingState::Missed && c.today() - o.asked < 21) { if (c.findRel(who, c.player_)->trust < 30) return {false, "\"Like last time?\" says " + n + "."}; }
  if (like < need) return {false, like < -10 ? n + " does not even slow down." : "\"That's kind,\" says " + n + ", and doesn't say yes. You don't know each other well enough yet."};
  sync(); Confidant w(*this); Outing o; o.id = near_->next++; o.town = static_cast<int16_t>(T); o.who = who; o.kind = k; o.state = OutingState::Agreed; o.asked = c.today(); o.place = k == OutingKind::Supper ? c.playerHome() : Confidant::spot(c, c.P(who), k);
  o.when = w.slot(c.P(who), k, 0); for (int i = 0; i < 6 && w.taken(o.when); ++i) o.when += kDay; near_->outings.push_back(o); add(c.rel(who, c.player_).affection, 1);
  return {true, "\"I'd like that,\" says " + n + ". You settle on " + clockOn(now_, o.when) + "."};
}

DeedResult Region::confide(Id who) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "You would have to be in town."}; const int T = player_; { Town& c = at(T); if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_ || c.P(who).visitor) return {false, "They are not here."}; const DeedResult near = c.approach(who); if (!near.ok) return near; } sync();
  const std::string n = town(T).P(who).given; if (town(T).asleep(town(T).P(who))) return {false, n + " is asleep."}; if (town(T).age(town(T).P(who)) < 16) return {false, n + " tells you about a beetle. It is a very long story, and nobody else is to know."};
  { const Town& c = town(T); const Rel* l = c.findRel(who, c.player_); if (!l || l->affection < 15) return {false, "\"Nothing I'd tell you,\" says " + n + ", not unkindly."}; for (const Confidence& q : near_->told) if (q.soul == c.P(who).soul && c.today() - q.day < 12) return {false, n + " has said enough for now, and looks lighter for it."}; }
  std::string t; int got = 0; { Confidant w(*this); got = w.open(T, who, t); } at(T).advance(20); sync();
  return got == 1 ? DeedResult{true, n + " looks to see who is near, and sits down. " + t} : got == 2 ? DeedResult{false, n + " starts to say something, and then asks about the weather. There is something. They don't trust you with it yet."} : DeedResult{false, "\"You know all there is,\" says " + n + ". \"There's less to me than you'd think.\""};
}

std::string Region::betrayRefusal(int index, Id to) const {
  if (index < 0 || index >= static_cast<int>(near_->told.size())) return "You know nothing of the kind.";
  const Confidence& q = near_->told[ix(index)]; if (q.state > SecretState::Proven) return "You have told somebody already. It doesn't get truer.";
  if (player_ != q.town || outside_ || depths_->inside >= 0) return "You would have to be in " + town(q.town).name() + ".";
  const Town& c = town(player_); if (to < 0 || to >= static_cast<Id>(c.people_.size()) || to == c.player_ || c.P(to).soul == q.soul || !c.resident(c.P(to))) return "They are not here.";
  if (const Id who = c.localOf(q.soul); who < 0 || !c.P(who).alive) return "It doesn't matter any more.";
  return c.age(c.P(to)) < 14 ? "They are a child." : "";
}

DeedResult Region::betray(int index, Id to) {
  sync(); if (const std::string no = betrayRefusal(index, to); !no.empty()) return {false, no}; const int T = player_; { Town& c = at(T); const DeedResult near = c.approach(to); if (!near.ok) return near; if (c.asleep(c.P(to))) return {false, c.P(to).given + " is asleep."}; c.advance(5); } sync();
  if (const std::string no = betrayRefusal(index, to); !no.empty()) return {false, no};
  Town& c = at(T); Confidence& q = near_->told[ix(index)]; const Id who = c.localOf(q.soul); c.rel(to, who); c.rel(who, to); Rel& l = c.rel(to, who); const std::string n = c.P(who).given, x = c.P(to).given; std::string t; float found = 0.35f + 0.25f * c.P(to).trait[Sociability] + l.affection * 0.003f;
  switch (q.kind) {
    case SecretKind::Killing: case SecretKind::Stealing: { c.learn(c.P(to), q.ref, who, c.player_, 1, 0.9f); found += 0.2f; t = x + " doesn't say anything for a while. \"" + n + ",\" they say at last. Nobody in " + c.name() + " is going to keep that to themselves for long."; break; }
    case SecretKind::Gift: case SecretKind::Devil: { float by = 30; for (Dread& e : magic_->dread) if (e.town == T && e.soul == q.soul) { e.heat = clampf(e.heat + by, 0, 100); by = 0; } if (by > 0) magic_->dread.push_back({static_cast<int16_t>(T), q.soul, by}); if (q.kind == SecretKind::Gift) for (Mage& g : magic_->mages) if (g.soul == q.soul && g.renown == Renown::Hidden) g.renown = Renown::Whispered;
      add(l.trust, -15); t = x + " makes a sign with two fingers, and looks at " + n + "'s window, and then at every window. People are going to talk."; found += 0.15f; break; }
    case SecretKind::Outlaw: case SecretKind::Hand: { if (q.kind == SecretKind::Outlaw && q.ref >= 0 && q.ref < static_cast<int32_t>(powers_->list.size())) powers_->list[ix(q.ref)].heat = clampf(powers_->list[ix(q.ref)].heat + 8, 0, 100); add(l.trust, -20); add(l.respect, -10); l.fear = clampf(l.fear + 18, 0, 100); t = x + " goes rather pale. \"I've had " + n + " to supper,\" they say."; found += 0.2f; break; }
    case SecretKind::Love: {
      if (c.P(to).soul == q.ref) { found += 0.3f; if (c.P(to).partner < 0 && c.attractedTo(c.P(to), c.P(who))) { l.attraction = clampf(l.attraction + 24, 0, 100); add(l.affection, 10); t = x + " says \"" + n + "?\" and then says it again, differently."; } else { add(l.affection, -3); t = x + " is kind about it, and very clear. They will be careful around " + n + " now, and " + n + " will wonder why."; } }
      else if (c.P(who).partner == to) { found = 1; add(l.affection, -40); add(l.trust, -45); c.happen(Ev::Quarrel, to, who, c.P(to).act.place, 0, 1); t = x + " thanks you, puts down what they were holding, and walks home. You can hear it from the street."; }
      else { add(l.respect, -4); t = x + " is delighted. It will be all over " + c.name() + " by supper."; found += 0.15f; } break; }
    case SecretKind::Marriage: if (c.P(who).partner == to) { found = 1; add(l.affection, -15); t = x + " looks at you for a long time. \"I know,\" they say. \"I was there.\""; } else { add(l.respect, -3); t = "\"Everybody knows that,\" says " + x + ". They didn't, until now."; } break;
    default: add(l.respect, -5); t = index % 2 ? x + " laughs, and then sees that you weren't told it as a joke." : "\"Why are you telling me?\" says " + x + ". It is a fair question."; break;
  }
  q.state = SecretState::Told; { Confidant w(*this); q.due = w.d.chance(found) ? c.today() + 1 + w.d.below(3) : 0; } add(c.rel(to, c.player_).trust, -3); return {true, t};
}

std::string Region::hopeText(Id who) const {
  if (player_ < 0 || who < 0 || who >= static_cast<Id>(town(player_).people_.size())) return "";
  const Town& c = town(player_); const Person& p = c.P(who); if (!c.resident(p) || c.age(p) < 18 || p.household < 0) return ""; const float has = c.houseOf(p).coin; const bool mate = p.partner >= 0;
  switch (p.dream) {
    case Dream::OwnBusiness: return "Wants a shop of their own. " + std::string(has < 260 ? "It takes about 260 coins to be taken seriously, and they have " + std::to_string(static_cast<int>(has)) + "." : "They have the money. Now a door has to come empty.");
    case Dream::FindLove: return mate ? "Wants a life with " + c.P(p.partner).given + ", and is getting there." : "Wants somebody to come home to, and keeps meeting nobody new.";
    case Dream::RaiseFamily: return mate ? "Wants a full table. Children cost money, and sleep." : "Wants a family, and has nobody to have it with.";
    case Dream::MasterCraft: return p.business < 0 ? "Wants to be the best at something, and has no work to be good at." : "Wants to be the best there is at what they do. " + std::string(p.skill[static_cast<int>(c.B(p.business).kind)] > 65 ? "They are close." : "There is a long way to go, and nobody to show them.");
    case Dream::Wealth: return "Wants to be rich, and has " + coin(has) + ".";
    case Dream::SeeWorld: return c.houseOf(p).members.size() > 1 ? "Wants to see what is past the horizon, and has people here who need them." : "Wants to see what is past the horizon. Only the fare is in the way.";
    case Dream::BeRespected: return "Wants people to look up when they walk in. Somebody would have to go first.";
    default: { const Rel* worst = nullptr; for (const Rel& l : p.rels) if (c.resident(c.P(l.other)) && l.affection < -20 && (!worst || l.affection < worst->affection)) worst = &l; return worst ? "Wants a quiet life, and can't have one while " + c.P(worst->other).given + " lives in the same town." : "Wants a quiet life, and very nearly has it."; }
  }
}

std::vector<HopeWay> Region::hopeWays(Id who) const {
  std::vector<HopeWay> out; if (hopeText(who).empty() || outside_ || depths_->inside >= 0 || who == town(player_).player_) return out; const Town& c = town(player_); const Person& p = c.P(who); const Person& me = c.P(c.player_); const Rel* l = c.findRel(who, c.player_); if (!l || l->affection < 12) return out;
  for (const Hoped& h : near_->hoped) if (h.soul == p.soul && h.dream == p.dream && (h.letter > 0 || c.today() - h.day < 21)) return out;  // let it do its work
  const float purse = c.houseOf(me).coin; const bool single = p.partner < 0;
  if (single && (p.dream == Dream::FindLove || p.dream == Dream::RaiseFamily)) {
    std::vector<std::pair<float, Id>> v; for (const Person& q : c.people_) if (q.id != who && c.resident(q) && q.partner < 0 && c.attractedTo(p, q) && c.attractedTo(q, p) && !c.related(p, q)) if (const Rel* k = c.findRel(q.id, c.player_); k && k->affection > 5) v.push_back({-c.compat(p, q), q.id});
    std::sort(v.begin(), v.end()); for (size_t i = 0; i < v.size() && i < 3; ++i) out.push_back({0, "Introduce them to " + c.fullName(v[i].second), v[i].second});
  }
  if (p.dream == Dream::OwnBusiness && c.houseOf(p).coin < 260 && purse >= 150) out.push_back({1, "Put 150 coins towards the shop", None});
  if (p.dream == Dream::RaiseFamily && !single && purse >= 50) out.push_back({1, "Give 50 coins for the cradle and everything after", None});
  if (p.dream == Dream::Wealth && purse >= 100) out.push_back({1, "Lend them 100 coins to make more with", None});
  if (p.dream == Dream::MasterCraft && p.business >= 0) { const int k = static_cast<int>(c.B(p.business).kind); if (k < kBizKinds && me.skill[k] > p.skill[k] + 5) out.push_back({2, "Teach them what you know", None}); if (purse >= 40) out.push_back({1, "Buy them good tools, for 40 coins", None}); }
  if (p.dream == Dream::SeeWorld) { if (c.houseOf(p).members.size() == 1 && single && purse >= 160) out.push_back({3, "Pay their way out, 160 coins, and say goodbye", None}); out.push_back({4, "Tell them about everywhere you have been", None}); }
  if (p.dream == Dream::BeRespected) out.push_back({5, "Speak well of them, loudly, where people can hear", None});
  if (p.dream == Dream::QuietLife) { const Rel* worst = nullptr; for (const Rel& q : p.rels) if (q.other != c.player_ && c.resident(c.P(q.other)) && q.affection < -20 && (!worst || q.affection < worst->affection)) worst = &q; if (worst) out.push_back({6, "Make peace between them and " + c.P(worst->other).given, worst->other}); }
  return out;
}

DeedResult Region::helpHope(Id who, int way, Id other) {
  sync(); bool can = false; for (const HopeWay& h : hopeWays(who)) can = can || (h.way == way && h.other == other); if (!can) return {false, "There is nothing you can do about that today."}; const int T = player_;
  { Town& c = at(T); const DeedResult near = c.approach(who); if (!near.ok) return near; if (c.asleep(c.P(who))) return {false, c.P(who).given + " is asleep."}; } sync(); can = false; for (const HopeWay& h : hopeWays(who)) can = can || (h.way == way && h.other == other); if (!can) return {false, "The moment has gone."};
  Town& c = at(T); Person& p = c.P(who); const std::string n = p.given; float& purse = c.houseOf(c.P(c.player_)).coin; std::string t; float fond = 6, faith = 5; int mins = 30; Hoped h; h.soul = p.soul; h.dream = p.dream; h.day = c.today(); h.name = n;
  switch (way) {
    case 0: { Person& q = c.P(other); const float fit = c.compat(p, q); c.rel(who, other); c.rel(other, who); for (Id i : {who, other}) { Rel& l = c.rel(i, i == who ? other : who); l.familiarity = clampf(l.familiarity + 25, 0, 100); add(l.affection, 6 + fit * 22); l.attraction = clampf(l.attraction + std::max(0.0f, 12 + fit * 26), 0, 100); } mins = 60;
      t = fit > 0.25f ? "You say " + q.given + "'s name, and " + n + "'s, and after that you might as well not be there. You finish your drink and leave them to it." : fit > -0.1f ? "They are both very polite. They agree about the weather. At the end " + q.given + " laughs at something, and " + n + " looks as if they had won a prize." : "It is the longest hour of your life. " + n + " thanks you for trying."; break; }
    case 1: { const float sum = p.dream == Dream::OwnBusiness ? 150.0f : p.dream == Dream::RaiseFamily ? 50.0f : p.dream == Dream::Wealth ? 100.0f : 40.0f; purse -= sum; fond = 10; faith = 8;
      if (p.dream == Dream::MasterCraft) { const int k = static_cast<int>(c.B(p.business).kind); const float was = p.skill[k]; p.skill[k] = clampf(was + 3, 0, 100); c.mastery(p, was); t = n + " turns them over and over, and tries the edge on a thumb, and can't think of a joke."; }
      else { c.houseOf(p).coin += sum; t = p.dream == Dream::OwnBusiness ? n + " counts it, and counts it again, and then writes your name on the first page of a new ledger." : p.dream == Dream::RaiseFamily ? n + " says it is too much, and then tells you exactly what it will be spent on." : p.soul % 2 ? n + " shakes your hand as if it were a contract. It may be the only one they ever keep." : n + " already knows what it is for. It was written down. There is a page for each year."; } break; }
    case 2: { const int k = static_cast<int>(c.B(p.business).kind); const float was = p.skill[k]; p.skill[k] = clampf(was + 5, 0, 100); c.mastery(p, was); mins = 120; add(c.rel(who, c.player_).respect, 10); t = "You show " + n + " the thing nobody showed you. They get it wrong, and wrong, and then they get it, and look up."; break; }
    case 3: purse -= 160; c.houseOf(p).coin += 160; fond = 25; faith = 20; h.letter = c.today() + 24; { const int32_t e = c.happen(Ev::DreamCameTrue, who, None, p.act.place, static_cast<float>(p.dream), 1); c.noteLife(who, e); } c.emigrate(p.household); t = n + " doesn't believe you, and then does. They are going to pack one bag. They ask you to have the blue bowl. You are not to come to the gate, they say, or they won't go."; break;
    case 4: p.joy = clampf(p.joy + 25, 0, 100); mins = 60; t = n + " asks what the bread is like there. They ask what the mornings are like. They don't ask when you are going again, and you can see them not asking."; break;
    case 5: { int k = 0; for (Id i : c.L(p.act.place).occupants) if (i != who && i != c.player_ && c.awakeHere(c.P(i), p.act.place) && c.age(c.P(i)) >= 14) { c.rel(i, who); add(c.rel(i, who).respect, 12); ++k; } fond = k ? 7.0f : 2.0f; if (!k) { c.advance(5); return {false, "There is nobody here to hear it. " + n + " looks at you as if you had started to sing."}; } t = "You tell it a little better than it was. " + std::to_string(k) + (k == 1 ? " person looks" : " people look") + " at " + n + ", and then look again. " + n + " studies the floor and is taller than before."; break; }
    default: { c.rel(who, other); c.rel(other, who); for (Id i : {who, other}) add(c.rel(i, i == who ? other : who).affection, 30); c.happen(Ev::Reconciled, who, other, p.act.place, 0, 0); mins = 90; const std::string x = c.P(other).given; const uint64_t k = mix64(static_cast<uint64_t>(c.P(other).soul) * 31u + static_cast<uint64_t>(p.soul)) % 4;
      t = k == 0 ? "It takes an hour and a half, and you are called a meddler by both of them. Then " + x + " says it was never about the fence, and " + n + " says no, it wasn't." : k == 1 ? "You carry what one said to the other, and leave out the worst half, both ways. By the fourth trip they have noticed what you're doing. By the fifth they are laughing at you, together." : k == 2 ? x + " says sorry first, badly. " + n + " says it back, worse. Nobody shakes hands. But they walk out of the door at the same time, and neither one waits for the other to go." : "It turns out that " + n + " remembers it one way and " + x + " remembers it another, and that neither of them was even there for the part they are angriest about."; break; }
  }
  { Rel& l = c.rel(who, c.player_); add(l.affection, fond); add(l.trust, faith); l.familiarity = clampf(l.familiarity + 8, 0, 100); l.lastMetDay = c.today(); }
  auto& v = near_->hoped; v.erase(std::remove_if(v.begin(), v.end(), [&](const Hoped& k) { return k.soul == h.soul; }), v.end()); v.push_back(h); if (v.size() > 100) v.erase(v.begin());
  c.advance(mins); sync(); return {true, t};
}

// What they say first, when there is something between you.
std::string Town::nearTalk(const Person& p) const {
  if (!near_ || player_ < 0 || p.player) return "";
  const int day = today(); const std::string you = P(player_).given;
  for (const Confidence& q : near_->told) if (q.soul == p.soul && q.state == SecretState::Found && day - q.due < 90) return day - q.due < 20 ? "I told you one thing. One thing, in all this time, and I told it to you." : "I'm sure you've told everybody I said hello.";
  for (const Outing& o : near_->outings) {
    if (o.town != index_ || o.who != p.id) continue;
    const std::string x = o.other >= 0 ? P(o.other).given : ""; const int ahead = static_cast<int>(o.when / kDay) - day; const std::string when = ahead <= 0 ? (o.when % kDay >= hm(16) ? "tonight" : "later today") : ahead == 1 ? "tomorrow" : "in " + std::to_string(ahead) + " days";
    if (o.state == OutingState::Asked) switch (o.kind) {
      case OutingKind::Supper: return you + "! Come and eat with us, " + when + ". There's enough. There's always enough if nobody looks at it too hard.";
      case OutingKind::Drink: return "There you are. Let me stand you a drink, " + when + ". I won't be argued with.";
      case OutingKind::Hobby: return "I'll be " + std::string(p.hobby == Hobby::Dice ? "at the dice" : p.hobby == Hobby::Gardening ? "in the garden" : hobbyName(p.hobby)) + ", " + when + ". It's better with two. Will you come?";
      case OutingKind::Walk: return "Walk with me, " + when + "? I think better when I'm moving, and I've some thinking to do.";
      case OutingKind::SitWith: return x + " is no better. I haven't slept. I hate to ask it. Would you sit up with us, " + when + "?";
      case OutingKind::Grave: return "I'm going up to see " + x + ", " + when + ". I keep not going. Would you come with me?";
      case OutingKind::Lesson: return x + " won't stop asking about what you do. Would you show them something, " + when + "? An hour. You can send them home if they touch things.";
      default: return "I'm short of hands, " + when + ". I wouldn't ask, but I've asked everybody else.";
    }
    if (o.state == OutingState::Agreed && ahead <= 1) return "You haven't forgotten, have you? I'll see you " + when + ".";
    if (o.state == OutingState::Missed && day - static_cast<int>(o.when / kDay) < 20) return o.kind == OutingKind::Supper ? "We laid a place for you. I said you'd been held up. Were you held up?" : o.kind == OutingKind::Grave ? "I went on my own, in the end. It was all right. I'd have liked not to." : o.kind == OutingKind::SitWith ? "It was a long night. I kept thinking I heard the door." : "I waited. It's all right. I only thought you'd say.";
  }
  for (const Confidence& q : near_->told) if (q.soul == p.soul && q.state == SecretState::Proven && day - q.due < 14) return "You never said a word, did you? About what I told you. I've been listening for it. Thank you.";
  return "";
}

bool Region::nearSound() const {
  const Nearness& w = *near_; if (w.outings.size() > 1000 || w.told.size() > 1000 || w.hoped.size() > 1000 || w.notes.size() > 1000 || w.next < 0 || w.next > 1000000000) return false;
  const auto real = [&](int32_t soul) { return soul >= 0 && soul >> 20 < size() && (soul & 0xfffff) < static_cast<int32_t>(town(soul >> 20).people_.size()); };
  const auto day = [&](int64_t d) { return d >= 0 && d < now_ / kDay + kDaysPerYear; };
  for (const Outing& o : w.outings) { if (o.town < 0 || o.town >= size() || o.kind >= OutingKind::Count || o.state > OutingState::Lapsed || !day(static_cast<int64_t>(o.when / kDay)) || o.when < 0 || !day(o.asked)) return false; const Town& c = town(o.town); const int n = static_cast<int>(c.people_.size()); if (o.who < 0 || o.who >= n || o.other < None || o.other >= n || o.place < 0 || o.place >= static_cast<Id>(c.places_.size())) return false; if (o.other < 0 && (o.kind == OutingKind::SitWith || o.kind == OutingKind::Grave || o.kind == OutingKind::Lesson)) return false; }
  for (const Confidence& q : w.told) if (q.town < 0 || q.town >= size() || q.kind >= SecretKind::Count || q.state > SecretState::Found || !real(q.soul) || !day(q.day) || !day(q.due)) return false;
  for (const Hoped& h : w.hoped) if (h.dream >= Dream::Count || !real(h.soul) || !day(h.day) || !day(h.letter)) return false;
  for (const NearNote& q : w.notes) if (!day(q.day)) return false;
  return true;
}

}  // namespace hz
