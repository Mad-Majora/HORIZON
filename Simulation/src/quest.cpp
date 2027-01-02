// The night the Lantern Spire went out. See quest.h.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
void add(float& v, float by) { v = clampf(v + by, -100, 100); }
std::string put(std::string s, const std::string& n) { for (size_t k; (k = s.find('%')) != std::string::npos;) s.replace(k, 1, n); return s; }
std::string low(std::string s) { if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = static_cast<char>(s[0] + 32); return s; }
std::string count(int n) { static const char* const w[] = {"no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"}; return n >= 0 && n <= 12 ? w[n] : std::to_string(n); }

// Every settlement has somebody to blame, and every one of them is wrong.
Blame blameOf(const std::string& town, int index) {
  if (index == 0) return Blame::TwoHouses;
  if (town == "Thornwick") return Blame::Ghost;
  if (town == "Millbrook") return Blame::Grudge;
  if (town == "Ravenholt") return Blame::Silence;
  static const Blame other[] = {Blame::Mages, Blame::Temple, Blame::Stranger, Blame::Grudge}; return other[index % 4];
}
const char* const kBlame[static_cast<int>(Blame::Count)][3] = {
  {"Well, it wasn't the ghost. I'm only saying, because people will say it was the ghost, and we haven't got one.", "There's no ghost here. And if there were, it's been in all week.", "Somebody heard crying by the presses, the night it went. It was the wind. We don't have a ghost for it to have been."},
  {"Ask the big houses. One of them will have put it out to spite the other. They'd put out the moon.", "@ did it. Or the other lot did it, so that we'd say it was @. It's always one of those.", "There'll be a paper somewhere with a seal on it, and somebody's been paid. You don't put out a light like that for nothing."},
  {"It'll be Thornwick. I don't know how. I know they still owe us for a wheel.", "Nobody wants to say a name. I'll say a name. I've got a list of names.", "Somebody didn't pay for something. That's what it always is, in the end."},
  {"Out, is it.", "We burn charcoal. We know what a fire does when it's done. That's all I'll say, and it's more than I meant to.", "We saw. We went in and shut the doors. I don't know what else you'd want us to do about it."},
  {"Magic. What else burns with nobody feeding it? One of them has leaned on something, and it's snapped.", "I'm not saying round up the mages. I'm saying ask them where they were.", "There's a chalkboard in the city that says how the Mana lies. Somebody ought to go and hit it."},
  {"The temple was always sour about that light. It wasn't one of theirs.", "Somebody stopped praying. I'm not looking at anybody. I'm looking at the floor.", "They've rung the bell for it twice. I don't think it's that sort of light."},
  {"Nothing like this happened before we had strangers. No offense. Some offense.", "Somebody walked in from somewhere. Somebody always does, just before.", "I don't know you that well, do I? And it was lit before I didn't know you."}};
const char* const kBlameName[static_cast<int>(Blame::Count)] = {"blames the ghost it says it hasn't got", "blames the big houses", "blames whoever owes it money", "won't say what it thinks", "blames the mages", "blames the temple", "blames strangers"};

// What is left when the thing itself has gone. % is a name they can no longer place.
std::string lossSays(LossKind k, const std::string& n, uint64_t w) {
  static const char* const t[static_cast<int>(LossKind::Count)][3] = {
    {"Do you know a tune that goes, well, that's it. I had it this morning. My mother had it before me.", "I've been standing here trying to whistle. I know there's a second half. I've always known there's a second half.", "The children asked for the song and I opened my mouth, and there wasn't one."},
    {"I set out for %'s house and I came to a corner, and I didn't know which way. I've been going there for years. I came home.", "Somebody called % waved at me. I waved back. I've been trying since breakfast to think why they'd look so pleased.", "What do I usually talk to % about? You don't know. Why would you know. I thought I'd ask."},
    {"I had flowers in my hand and I was at the graves, and I couldn't think which one. I put them on all of them, a bit each.", "There's a second cup on my shelf, and I can't think who it's for. I can't make myself move it, either.", "I woke up sad. It had a name in it, yesterday. Now it's only sad."},
    {"I'm told I can't stand %. I'm told it goes back years. They seem all right to me.", "% crossed the road so as not to meet me. I shouted good morning. You should have seen their face.", "I know I was angry. I kept it so carefully. I can't find it anywhere."},
    {"Have we met? Don't tell me. No. Tell me.", "I'm sorry. You were saying something, and you said it as if I knew you.", "You've a face like somebody I'd get on with. Isn't that odd?"},
    {"I picked up my tools and looked at them. My hands went on without me for a bit, and then they stopped too.", "I've done this a thousand times. Today I had to ask the apprentice, and the apprentice thought I was joking.", "There's a knack to it. I had it. I can tell you exactly where it used to be."},
    {"I said I'd do something, didn't I? For you? I've been carrying that about all day, and it's only the outside of it.", "I owe somebody something. Is it you?", "I tied a string on my finger so I'd remember. It's a very good knot."}};
  return put(t[static_cast<int>(k)][w % 3], n);
}
const char* lossShort(LossKind k) {
  switch (k) {
    case LossKind::Tune: return "has lost a tune"; case LossKind::Way: return "can't place somebody they have known for years"; case LossKind::Grave: return "can't think whose grave they used to visit";
    case LossKind::Grudge: return "has forgotten a quarrel"; case LossKind::You: return "isn't sure they know you"; case LossKind::Craft: return "has lost the knack of something"; default: return "has forgotten a promise";
  }
}
}  // namespace

const char* lossText(LossKind k) { return k < LossKind::Count ? lossShort(k) : ""; }

struct Lamplighter {
  Region& r; Vigil& w; Rng d{1};
  explicit Lamplighter(Region& region) : r(region), w(*region.vigil_) { d.s = w.dice; }
  ~Lamplighter() { w.dice = d.s; }
  Lamplighter(const Lamplighter&) = delete;
  Lamplighter& operator=(const Lamplighter&) = delete;

  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  void note(const std::string& t) { w.notes.push_back({today(), t}); if (w.notes.size() > 40) w.notes.erase(w.notes.begin()); }
  static bool grown(const Town& c, const Person& p) { return c.resident(p) && c.age(p) >= 16; }

  // Takes everything one person knows of another.
  static void erase(Town& c, Id from, Id of) {
    Person& p = c.P(from); p.rels.erase(std::remove_if(p.rels.begin(), p.rels.end(), [&](const Rel& k) { return k.other == of; }), p.rels.end());
    p.memories.erase(std::remove_if(p.memories.begin(), p.memories.end(), [&](const Memory& m) { const Event* e = c.findEvent(m.event); return e && (e->a == of || e->b == of); }), p.memories.end());
  }
  void record(int32_t soul, int32_t about, LossKind k, bool given) { w.losses.push_back({soul, about, today(), k, given}); if (w.losses.size() > 240) w.losses.erase(w.losses.begin()); }

  // One thing goes, chosen from what this person really has.
  LossKind lose(Town& c, Id who, bool given) {
    Person& p = c.P(who); std::vector<LossKind> can{LossKind::Tune}; Id way = None, grave = None, foe = None; float best = 14; bool you = false; int knack = 0;
    for (const Rel& k : p.rels) {
      const Person& q = c.P(k.other); if (q.player) { you = k.familiarity > 20; continue; }
      if (!q.alive) { if (k.affection > 30 && (grave < 0 || d.chance(0.3f))) grave = k.other; continue; }
      if (k.affection < -30) foe = k.other;
      else if (k.affection > 8 && k.familiarity > best && q.household != p.household) { way = k.other; best = k.familiarity; }
    }
    for (int i = 1; i < kBizKinds; ++i) if (p.skill[i] > p.skill[knack]) knack = i;
    if (way >= 0) { can.push_back(LossKind::Way); can.push_back(LossKind::Way); }
    if (!given) { if (grave >= 0) can.push_back(LossKind::Grave); if (foe >= 0) can.push_back(LossKind::Grudge); if (you) can.push_back(LossKind::You); if (p.skill[knack] > 30) can.push_back(LossKind::Craft); }
    LossKind k = can[ix(d.below(static_cast<int>(can.size())))]; int32_t about = -1;
    if (!given) if (const auto q = std::find(w.willing.begin(), w.willing.end(), p.soul); q != w.willing.end() && d.chance(0.5f)) { w.willing.erase(q); k = LossKind::Promise; }
    switch (k) {
      case LossKind::Way: { Rel& l = c.rel(who, way); l.familiarity *= 0.25f; l.affection *= 0.5f; about = c.P(way).soul; break; }
      case LossKind::Grave: about = c.P(grave).soul; erase(c, who, grave); break;
      case LossKind::Grudge: { Rel& l = c.rel(who, foe); l.affection = l.trust = 0; l.fear = 0; about = c.P(foe).soul; break; }
      case LossKind::You: { Rel& l = c.rel(who, c.player_); l.familiarity *= 0.4f; l.affection *= 0.7f; l.trust *= 0.7f; break; }
      case LossKind::Craft: p.skill[knack] *= 0.75f; break;
      default: p.joy = clampf(p.joy - 20, 0, 100); break;
    }
    if (!given) p.mood = clampf(p.mood - 6, -100, 100);
    record(p.soul, about, k, given); return k;
  }

  void goOut() {
    const Town& c = r.at(r.player_); const Person& me = c.P(c.player_); w.stage = SpireStage::Dark; w.dark = today(); w.shown = false; w.heard.assign(ix(r.size()), 0);
    const bool under = r.depths_->inside >= 0, out = r.outside_ || me.away;
    w.opening = std::string(under ? "You don't see it happen. When you come up again, people will still be standing where they stopped. " : out ? "You are on the road, and it is the hour when you would look for it. " : c.asleep(me) ? "You are asleep. It is the quiet that wakes you: nobody in " + c.name_ + " is talking. " : "It is dusk in " + c.name_ + ". Somebody in the street has stopped walking, and then somebody else has. ") +
      "For as long as anybody can remember, nobody has lit the Lantern Spire, and it has burned every night.\n\nTonight it doesn't.\n\n" + (out || under ? "There is only the hill, and the sky behind it." : "Nobody says anything. A child asks when it's going to start. Then, one at a time, people go indoors, and you hear the bolts.");
    for (auto& t : r.towns_) { const Id at = t->findPlace(PlaceKind::Square, None); if (at >= 0) t->happen(Ev::SpireDark, None, None, at, 0, 3); for (Person& p : t->people_) if (t->resident(p) && !t->asleep(p)) p.mood = clampf(p.mood - 8, -100, 100); }
    note("The light in the Lantern Spire didn't come on. Nobody has ever lit it, so nobody knows who to ask.");
  }

  void forgetting() {
    const float pull = 0.5f + std::fabs(r.magic_->mana) / 70.0f; const bool early = w.stage != SpireStage::Left;
    for (int t = 0; t < r.size(); ++t) {
      Town& c = r.at(t); std::vector<Id> who; for (const Person& p : c.people_) if (grown(c, p) && !(w.lost(p.soul) && today() - w.lost(p.soul)->day < 40)) who.push_back(p.id); if (who.empty()) continue;
      int n = 0; for (float e = pull * (early ? 1.0f : 0.6f) * static_cast<float>(who.size()) / 220.0f; e > 0; e -= 1) n += d.chance(std::min(1.0f, e));
      if (t == r.player_ && !w.met) n = std::max(n, 1);   // somebody the player could run into
      for (int k = 0; k < n; ++k) lose(c, who[ix(d.below(static_cast<int>(who.size())))], false);
    }
    // And being wrong about it costs something.
    for (int t = 0; early && t < r.size(); ++t) if (blameOf(r.at(t).name_, t) == Blame::Mages) { float& f = r.magic_->fear[ix(t)]; if (f < 50) f += 1.5f; }
    if (early) { std::vector<int> h; for (size_t i = 0; i < r.powers_->list.size(); ++i) if (r.powers_->list[i].kind == PowerKind::House && r.powers_->list[i].standing) h.push_back(static_cast<int>(i)); if (h.size() > 1) for (int k = 0; k < 2; ++k) { float& s = r.powers_->list[ix(h[ix(k)])].stance[ix(h[ix(1 - k)])]; if (s > -60) s -= 1; } }
  }

  // A friend works out what it needs, and comes to say so.
  void offer() {
    if (w.friend_ >= 0) { const Town& c = r.at(r.homeOf(w.friend_)); const Id i = c.localOf(w.friend_); if (i < 0 || !c.P(i).alive || !dear(c, i)) w.friend_ = w.about = -1; return; }
    if (r.outside_ || today() - w.known < 1 || (w.offered && today() - w.offered < 14)) return;
    const Town& c = r.at(r.player_); Id best = None; float most = 0;
    for (const Person& p : c.people_) { if (!grown(c, p) || w.stranger(p.soul)) continue; const Rel* k = c.findRel(p.id, c.player_); if (!k || k->affection < 50 || k->trust < 30 || !dear(c, p.id)) continue; const float v = k->affection + 25 * p.trait[Kindness] + 15 * p.trait[Courage]; if (v > most) { most = v; best = p.id; } }
    if (best < 0) return;
    w.friend_ = c.P(best).soul; w.about = c.P(dear(c, best)->other).soul; w.offered = today(); note(c.fullName(best) + " wants to talk to you about the Spire.");
  }
  // Whom they loved most: the dead first, because that is whom people keep.
  static const Rel* dear(const Town& c, Id who) {
    const Rel* best = nullptr; float most = 0; for (const Rel& k : c.P(who).rels) { const Person& q = c.P(k.other); if (q.player || k.affection < 45) continue; const float v = k.affection + (q.alive ? 0 : 40) + (c.P(who).partner == k.other ? 10 : 0); if (v > most) { most = v; best = &k; } } return best;
  }

  void understand() { if (w.stage != SpireStage::Dark || !w.climbed || !w.met) return; w.stage = SpireStage::Known; w.known = today(); note("It isn't a lamp. It burns what people remember. It wants one whole memory to burn by, and whoever gives it won't have it any more."); }

  void relight(SpireEnd how, int32_t from, int32_t of, const std::string& t) {
    w.stage = SpireStage::Relit; w.end = how; w.relit = today(); w.gave = from; w.gone = of; w.closing = t; w.friend_ = w.about = -1; w.willing.clear(); w.asked.clear();
    for (auto& c : r.towns_) { const Id at = c->findPlace(PlaceKind::Square, None); if (at >= 0) c->happen(Ev::SpireLit, None, None, at, 0, 3); for (Person& p : c->people_) if (c->resident(p)) { p.mood = clampf(p.mood + 12, -100, 100); p.joy = clampf(p.joy + 15, 0, 100); } }
  }
};

void Region::openVigil(uint64_t seed) { vigil_ = std::make_unique<Vigil>(); vigil_->dice = mix64(seed ^ 0x53504952ULL); for (auto& t : towns_) t->vigil_ = vigil_.get(); }

void Region::vigilHourly(int hour) {
  Vigil& v = *vigil_; if (player_ < 0 || v.stage == SpireStage::Relit || spireMark() < 0) return;
  if (v.stage == SpireStage::Lit) {  // only once somebody has begun a life here, and has had a few days of it
    if (hour != 20 || life_->origin >= Origin::Count) return;
    const int lived = static_cast<int>(now_ / kDay) - life_->began; if (lived < 3) return;
    Lamplighter w(*this); if (lived >= 7 || w.d.chance(0.35f)) w.goOut();
    return;
  }
  if (v.heard.size() < towns_.size()) v.heard.resize(towns_.size(), 0);
  if (hour == 4) { Lamplighter w(*this); w.forgetting(); }
  if (hour == 10 && v.stage >= SpireStage::Known) { Lamplighter w(*this); w.offer(); }
}

int Region::spireMark() const { for (const Landmark& m : sights_->list) if (m.kind == LandmarkKind::Spire) return m.id; return -1; }

// ---------------------------------------------------------------- finding out
std::string Region::spireBlame(int t) const {
  if (t < 0 || t >= size() || t >= static_cast<int>(vigil_->heard.size()) || !vigil_->heard[ix(t)]) return "";
  return town(t).name() + " " + kBlameName[static_cast<int>(blameOf(town(t).name(), t))] + ".";
}
std::vector<Id> Region::spireLost() const {
  std::vector<Id> out; if (player_ < 0 || vigil_->lit()) return out; const Town& c = town(player_); const int day = static_cast<int>(now_ / kDay);
  for (size_t i = vigil_->losses.size(); i-- > 0 && out.size() < 4;) { const Loss& l = vigil_->losses[i]; if (day - l.day > 30 || homeOf(l.soul) != player_) continue; const Id p = c.localOf(l.soul); if (p >= 0 && c.resident(c.P(p)) && std::find(out.begin(), out.end(), p) == out.end()) out.push_back(p); }
  return out;
}

DeedResult Region::askSpire(Id who) {
  sync(); Vigil& v = *vigil_; if (v.stage == SpireStage::Lit) return {false, "There is nothing to ask. It is lit every night, and nobody lights it."};
  if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, "There is nobody here to ask."};
  Town& c = at(player_); if (const DeedResult near = c.approach(who); !near.ok) return near;
  sync(); const Person& p = c.P(who); const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 131u + static_cast<uint64_t>(static_cast<int>(now_ / kDay) / 3)); std::string s;
  if (c.asleep(p)) return {false, p.given + " is asleep."};
  const Loss* l = v.lost(p.soul);
  if (v.stage == SpireStage::Relit) s = v.gave == p.soul && v.end == SpireEnd::Friend ? c.spireTalk(p) : l && l->given ? "I gave it something. I don't know what. I hope it was worth having." : h % 3 == 0 ? "It's back. I don't want to know how. I sleep better not knowing." : h % 3 == 1 ? "It's a different color. Nobody else thinks so. It used to be yellower." : "I look for it first thing, when it gets dark. I never used to look.";
  else if (l && !l->given) {
    const Id about = l->about >= 0 ? c.localOf(l->about) : None; s = lossSays(l->kind, about >= 0 ? c.P(about).given : "somebody", h);
    if (!v.met) { Lamplighter w(*this); v.met = true; w.note(c.fullName(who) + " " + lossShort(l->kind) + ". It isn't age, and it isn't drink. It started when the light went out."); w.understand(); }
  } else if (c.age(p) < 12) s = h % 2 ? "I know who did it. I'm not allowed to say, because I don't know who did it." : "Is it coming back? Everybody says go to bed.";
  else if (p.visitor) s = h % 2 ? "I steered by it. I walked into a hedge." : "They're saying something different about it in every town I've come through.";
  else {
    std::string house = "one house"; for (const Power& q : powers_->list) if (q.kind == PowerKind::House && q.standing) { house = q.name; break; }
    s = kBlame[static_cast<int>(blameOf(c.name_, player_))][h % 3]; for (size_t k; (k = s.find('@')) != std::string::npos;) s.replace(k, 1, house);
    if (s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32);
    if (v.heard.size() < towns_.size()) v.heard.resize(towns_.size(), 0);
    if (!v.heard[ix(player_)]) { v.heard[ix(player_)] = 1; Lamplighter w(*this); w.note(spireBlame(player_)); }
  }
  c.advance(5); sync(); return {true, "\"" + s + "\""};
}

bool Region::atSpire() const {
  const int m = spireMark(); if (!outside_ || m < 0) return false; const Landmark& s = sights_->list[ix(m)];
  return std::hypot(static_cast<float>(s.x) + 0.5f - cell_.x, static_cast<float>(s.y) + 0.5f - cell_.y) < 1.5f;
}

std::string Region::spireRefusal() const {
  if (player_ < 0) return "There is nobody to go.";
  const int m = spireMark(); if (m < 0) return "There is no Spire.";
  if (vigil_->stage == SpireStage::Lit) return "You could walk out and look at it, like anybody.";
  if (outside_ && !atSpire()) return "Set out from a town.";
  if (depths_->inside >= 0) return "Not from in here.";
  if (wilds_->facing >= 0) return facingText();
  if (const Town& c = town(player_); c.P(c.player_).jailUntilDay > c.today()) return "You are locked up."; else if (c.P(c.player_).injury > 0.6f) return "You are too badly hurt to climb anything.";
  if (!outside_ && landmarkMinutes(m) > 720) return "That is more than a day's walk from here. Get closer first.";
  return "";
}

// There, whatever is done at the top, and back. The player's town does not change while they are gone.
// Somebody who has walked there themselves stays where they are.
bool Region::climbTo(const std::vector<Id>& with) {
  if (atSpire()) { advance(5); return true; }
  const int mins = landmarkMinutes(spireMark()); for (Id i : with) depart(player_, i, Why::Friend); leaveTown(); advance(mins + 40); sights_->list[ix(spireMark())].seen = 1; return town(player_).P(town(player_).player_).alive;
}
void Region::climbDown(const std::vector<Id>& with) { if (atSpire()) { advance(5); return; } const int mins = landmarkMinutes(spireMark()); advance(mins + 20); enterTown(player_); for (Id i : with) homecome(player_, i); watchPlayer(); }

DeedResult Region::climbSpire() {
  sync(); if (const std::string no = spireRefusal(); !no.empty()) return {false, no};
  Vigil& v = *vigil_; if (v.stage == SpireStage::Relit) { const DeedResult seen = visitLandmark(spireMark()); return seen; }
  const bool first = !v.climbed; const int look = sights_->list[ix(spireMark())].look % 2; climbTo({}); std::string t;
  if (first) {
    t = std::string("The doorway is a little too tall. ") + (look ? "Everybody knows the stair inside stops after nine steps. You count nine, and there is a tenth, and it goes on until your legs shake." : "Everybody knows that everything inside has fallen in. It has, and somebody has swept around it. But there is a stair against the wall, and you climb it until your legs shake.") +
      " The walls are pale stone with no joints in them, as if they had been poured, or had grown.\n\nAt the top there is no lamp. There is no oil and no wick, and nowhere to put them. There is a hollow in the floor, worn smooth, about as wide as two hands. On the wall above it somebody has cut a circle, with a crack running through it.\n\nYou put your hand in the hollow. You had been humming on the way up, something of your mother's. For one breath there is light, white, all the way out to the hills. Then it is dark again, and you can't think how the tune went.";
    Lamplighter w(*this); v.climbed = true; w.note("You climbed the Spire. There is no lamp in it, only a hollow in the floor. You put your hand there, and it burned for one breath, and you lost a tune."); w.understand();
    t += v.met ? "\n\nYou sit on the top step for a long time. It isn't a lamp. It burns what people remember. It has nothing to burn now, and the whole Vale is going out a little at a time, the same way." : "\n\nYou go over it again on the way down. You are sure that there was a tune. You would like to know if it is only you.";
  } else t = v.stage == SpireStage::Dark ? "It is the same as before: the hollow, and the circle with the crack in it. You keep your hands in your pockets." : "You sit beside the hollow until you are cold. From here you can see every town that can't see you. It doesn't ask for anything. It would be easier if it did.";
  climbDown({}); return {true, t};
}

std::string Region::spireHint() const {
  const Vigil& v = *vigil_; const int blamed = static_cast<int>(std::count(v.heard.begin(), v.heard.end(), 1));
  if (v.stage == SpireStage::Dark) {
    if (v.climbed) return "It took a tune from you. Is anybody else missing something?";
    if (v.met) return "People are losing things, and it started when the light went out. Nobody has gone up to look.";
    return blamed == 0 ? "Everybody in town has an opinion. You could ask." : blamed == 1 ? "They are very sure about it here. Other towns might be sure of something else. Or you could go and look for yourself." : "They can't all be right. Somebody ought to climb up there and look.";
  }
  if (v.stage == SpireStage::Known) return "It needs one whole memory to burn by. Nobody is hurrying you, but people are still forgetting.";
  if (v.stage == SpireStage::Left) return "You have left it dark. People are still forgetting, slowly. You can change your mind.";
  return "";
}

// ---------------------------------------------------------------- what it can be given
std::vector<int32_t> Region::spireDear() const {
  std::vector<std::pair<float, int32_t>> l; if (player_ < 0 || (vigil_->stage != SpireStage::Known && vigil_->stage != SpireStage::Left)) return {};
  for (const auto& t : towns_) { if (t->player_ < 0) continue; for (const Person& p : t->people_) { if (!p.alive || p.player || p.visitor || vigil_->stranger(p.soul)) continue; const Rel* k = t->findRel(p.id, t->player_); if (k && k->affection >= 42 && k->familiarity >= 25) l.push_back({k->affection + k->familiarity * 0.3f + (p.partner == t->player_ ? 60.0f : 0.0f), p.soul}); } }
  std::sort(l.begin(), l.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; }); std::vector<int32_t> out; for (const auto& q : l) if (out.size() < 6) out.push_back(q.second); return out;
}

DeedResult Region::giveOwn(int32_t soul) {
  sync(); if (const std::string no = spireRefusal(); !no.empty()) return {false, no};
  const std::vector<int32_t> can = spireDear(); if (std::find(can.begin(), can.end(), soul) == can.end()) return {false, "It wants a whole memory, of somebody you love. That isn't one."};
  const int H = homeOf(soul); const Id there = town(H).localOf(soul); const std::string n = town(H).P(there).given; const bool wed = town(H).P(there).partner == town(H).player_;
  climbTo({}); Vigil& v = *vigil_;
  const std::string t = "You put both hands in the hollow and think of " + n + ". You start at the beginning, because you want to do it properly. The first thing they ever said to you. What they do with their hands. " + (wed ? "The day you married, and the argument on the way there. " : "The way they say your name when they are pretending to be cross. ") + "You go slowly. You find that you are describing somebody. You find that you are describing somebody very well, and that it is a pity you never met.\n\nThe light comes up through your fingers, and it doesn't hurt at all.\n\nAll over the Vale people are coming out of their doors. You stand at the top in the light with your face wet, and you can't think why.";
  for (auto& c : towns_) { const Id i = c->localOf(soul); if (c->player_ >= 0 && i >= 0) Lamplighter::erase(*c, c->player_, i); }
  { Nearness& k = *near_; k.told.erase(std::remove_if(k.told.begin(), k.told.end(), [&](const Confidence& q) { return q.soul == soul; }), k.told.end()); k.hoped.erase(std::remove_if(k.hoped.begin(), k.hoped.end(), [&](const Hoped& q) { return q.soul == soul; }), k.hoped.end()); }
  { Lamplighter w(*this); w.relight(SpireEnd::Own, kPlayerSoul, soul, t); v.strangers.push_back({soul, w.today(), 0}); w.note("You gave the Spire somebody you loved, and it is lit. You don't know who it was. They will know you."); }
  climbDown({}); return {true, t};
}

std::string Region::offerText() const {
  const Vigil& v = *vigil_; if (v.friend_ < 0 || player_ < 0) return ""; const Town& c = town(homeOf(v.friend_)); const Id i = c.localOf(v.friend_), a = c.localOf(v.about); if (i < 0 || a < 0) return ""; const Person &p = c.P(i), &q = c.P(a); const std::string n = q.given;
  const std::string who = p.partner == a ? "We were married before the roof was on. " : q.mother == i || q.father == i ? "I held " + n + " before anybody did. " : p.mother == a || p.father == a ? n + " brought me up. " : "";
  return !q.alive ? "\"Take " + n + ". I've thought about it. " + who + "I've had " + n + " to myself since they died, and it's heavy, and it's the best thing I've got. That's the kind it wants, isn't it? I mean it. Don't be kind to me about it.\""
                  : "\"I'd give it " + n + ". " + who + n + " would still be here. I'd only have to be told. I've thought about it, and I can learn somebody twice. I mean it.\"";
}
DeedResult Region::takeOffer() {
  sync(); Vigil& v = *vigil_; if (v.friend_ < 0 || (v.stage != SpireStage::Known && v.stage != SpireStage::Left)) return {false, "Nobody has offered."};
  if (const std::string no = spireRefusal(); !no.empty()) return {false, no};
  if (outside_) return {false, "They aren't here. It is a thing to walk to together. Go and fetch them."};
  Town& c = at(player_); const Id i = homeOf(v.friend_) == player_ ? c.localOf(v.friend_) : None, a = c.localOf(v.about); if (i < 0) return {false, "They are not in " + c.name_ + "."}; const Person& p = c.P(i); const std::string n = p.given, x = a >= 0 ? c.P(a).given : "";
  if (!c.resident(p) || a < 0 || !canGo(player_, p)) return {false, n + " can't come just now."};
  if (c.asleep(p)) return {false, n + " is asleep."};
  const int32_t soul = v.friend_, about = v.about; climbTo({i}); if (!c.P(i).alive) { climbDown({}); return {false, "You go back alone."}; }
  const std::string t = n + " talks about " + x + " all the way up, and you understand that you are being given it to look after. At the top they stop in the middle of a story, and laugh, and put their hands in the hollow.\n\n\"Oh,\" says " + n + ", \"it's warm.\"\n\nThen there is light, all the way out to the hills. " + n + " looks at it with their mouth open, like somebody at a fair. \"Did we do that?\" they say. \"What did we use?\"\n\nYou know how the story ended. You were told it on the stair.";
  Lamplighter::erase(c, i, a); { Rel& k = c.rel(i, c.player_); add(k.affection, 8); add(k.trust, 12); }
  { Lamplighter w(*this); w.record(soul, about, LossKind::Grave, true); w.relight(SpireEnd::Friend, soul, about, t); w.note(c.fullName(i) + " gave the Spire everything they had of " + x + ". You are the one who remembers it now."); }
  climbDown({i}); return {true, t};
}
DeedResult Region::refuseOffer() {
  sync(); Vigil& v = *vigil_; if (v.friend_ < 0) return {false, "Nobody has offered."}; Town& c = at(homeOf(v.friend_)); const Id i = c.localOf(v.friend_); const std::string n = i >= 0 ? c.P(i).given : "They";
  if (i >= 0 && c.player_ >= 0) { Rel& k = c.rel(i, c.player_); add(k.trust, 6); add(k.affection, 4); } v.friend_ = v.about = -1; return {true, n + " nods, and looks at their hands. \"I'd have done it,\" they say. \"I wanted you to know I'd have done it.\" They don't look sorry to be keeping it."};
}

// The long way: many people, each giving up something small.
std::string Region::smallRefusal(Id who) const {
  const Vigil& v = *vigil_; if ((v.stage != SpireStage::Known && v.stage != SpireStage::Left) || player_ < 0 || outside_ || depths_->inside >= 0) return "There is nothing to ask for.";
  const Town& c = town(player_); if (who < 0 || who >= static_cast<Id>(c.people_.size())) return "There is nobody to ask."; const Person& p = c.P(who);
  if (!c.resident(p) || c.age(p) < 16) return p.given + " isn't somebody you could ask.";
  if (std::find(v.willing.begin(), v.willing.end(), p.soul) != v.willing.end()) return p.given + " has said yes.";
  for (const SpireAsk& a : v.asked) if (a.soul == p.soul && static_cast<int>(now_ / kDay) - a.day < 10) return "You have asked " + p.given + " already.";
  return "";
}
int Region::smallTowns() const { std::vector<int> t; for (int32_t s : vigil_->willing) if (const int h = homeOf(s); std::find(t.begin(), t.end(), h) == t.end()) t.push_back(h); return static_cast<int>(t.size()); }
DeedResult Region::askSmall(Id who) {
  sync(); if (const std::string no = smallRefusal(who); !no.empty()) return {false, no}; Town& c = at(player_); if (const DeedResult near = c.approach(who); !near.ok) return near; sync();
  const Person& p = c.P(who); Vigil& v = *vigil_; const std::string n = p.given; if (c.asleep(p)) return {false, n + " is asleep."};
  const Rel* k = c.findRel(who, c.player_); const float liking = k ? k->affection + k->trust * 0.4f : 0; const bool burnt = v.lost(p.soul) != nullptr; const int day = static_cast<int>(now_ / kDay);
  const float heart = liking + 22 * p.trait[Kindness] + 14 * p.trait[Openness] + 8 * p.trait[Courage] - 8 * p.trait[Worry] + (burnt ? 14.0f : 0.0f) - (blameOf(c.name_, player_) == Blame::Silence ? 6.0f : 0.0f);
  v.asked.erase(std::remove_if(v.asked.begin(), v.asked.end(), [&](const SpireAsk& a) { return a.soul == p.soul || day - a.day > 30; }), v.asked.end()); v.asked.push_back({p.soul, day}); c.advance(10); sync();
  const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 17u); if (heart < 24) return {false, "\"" + std::string(liking < -10 ? "I wouldn't give you the time of day, and that grows back." : h % 3 == 0 ? "And how do I choose? What if I choose wrong, and I can't even tell that I did?" : h % 3 == 1 ? "I've little enough in there as it is. No. I'm sorry." : "You're asking me to burn something for a light. I've got candles.") + "\""};
  v.willing.push_back(p.soul); if (static_cast<int>(v.willing.size()) == kSmallNeed) { Lamplighter w(*this); w.note("Twelve people have said they will each give something small."); }
  return {true, "\"" + std::string(burnt ? "I've lost one thing already, and nobody asked me first. Yes. I'd like to be asked." : h % 4 == 0 ? "Something small. I've a recipe for a cake nobody likes. It can have that." : h % 4 == 1 ? "I know the way to a house that burned down. I've never known what to do with it. Yes." : h % 4 == 2 ? "The name of a dog I had. He was a very good dog. It had better be a good light." : "Will it hurt? No, don't tell me. Yes.") + "\""};
}
DeedResult Region::lightTogether() {
  sync(); Vigil& v = *vigil_; if (v.stage != SpireStage::Known && v.stage != SpireStage::Left) return {false, "There is nothing to do."}; if (const std::string no = spireRefusal(); !no.empty()) return {false, no};
  v.willing.erase(std::remove_if(v.willing.begin(), v.willing.end(), [&](int32_t s) { const Town& c = town(homeOf(s)); const Id i = c.localOf(s); return i < 0 || !c.P(i).alive; }), v.willing.end());
  const int need = std::min(kSmallTowns, size()); if (static_cast<int>(v.willing.size()) < kSmallNeed) return {false, "You have " + count(static_cast<int>(v.willing.size())) + ". It will take " + count(kSmallNeed) + "."}; if (smallTowns() < need) return {false, "They should come from at least " + count(need) + " towns. One town's memories are all of the same things."};
  climbTo({}); const std::vector<int32_t> all = v.willing; std::string first, last; int came = 0;
  for (int32_t s : all) { Town& c = at(homeOf(s)); const Id i = c.localOf(s); if (i < 0 || !c.P(i).alive) continue; { Lamplighter w(*this); w.lose(c, i, true); } Person& p = c.P(i); p.joy = clampf(p.joy + 25, 0, 100); p.social = clampf(p.social + 30, 0, 100); if (c.player_ >= 0) { Rel& k = c.rel(i, c.player_); add(k.affection, 8); add(k.respect, 15); k.familiarity = clampf(k.familiarity + 5, 0, 100); }
    for (int32_t o : all) if (o != s && homeOf(o) == c.index_) if (const Id j = c.localOf(o); j >= 0) { Rel& k = c.rel(i, j); add(k.affection, 10); k.familiarity = clampf(k.familiarity + 12, 0, 100); }
    (first.empty() ? first : last) = p.given; ++came; }
  const std::string t = "They come up the stair in the dark, " + count(came) + " of them, from towns that haven't stopped blaming each other. Nobody has brought a lantern, and everybody had assumed somebody else would. They stand around the hollow and are polite.\n\n" + first + " goes first. It is a very small light. Then the next one, and it is a little less small. Somebody gives it the way to a house that burned down. Somebody gives it the name of a dog, and says, before they do, that he was a very good dog, so that the rest of you will know it.\n\nBy the time " + last + " steps back you can see everybody's face. Nobody remembers what they gave. All of them remember being there.";
  { Lamplighter w(*this); w.relight(SpireEnd::Many, -1, -1, t); w.note("Twelve people gave the Spire something small, and it is lit."); } climbDown({}); return {true, t};
}

DeedResult Region::leaveDark() {
  sync(); Vigil& v = *vigil_; if (v.stage != SpireStage::Known) return {false, "There is nothing to decide."}; v.stage = SpireStage::Left; Lamplighter w(*this); w.note("You have left the Spire dark. Whatever it costs, it won't be somebody you chose.");
  return {true, "You decide that it isn't yours to light. Nobody asked you to. People will buy more candles, and learn the road again, and go on losing things a little at a time without quite knowing it, and some of what they lose will be quarrels.\n\nYou can change your mind. It will still be there."};
}

// ---------------------------------------------------------------- afterwards
std::string Region::strangerText(Id who) const {
  if (player_ < 0) return "";
  const Town& c = town(player_); if (who < 0 || who >= static_cast<Id>(c.people_.size())) return ""; const Person& p = c.P(who); const Stranger* s = vigil_->stranger(p.soul); if (!s) return "";
  if (s->met == 0) return "You have never seen this person before. They have just said your name.";
  if (s->met < kMeetings) return p.given + " knows you. You are still learning " + p.given + ".";
  return "You don't have back what you gave. You have this, which is newer.";
}
DeedResult Region::meetAgain(Id who) {
  sync(); if (strangerText(who).empty() || outside_ || depths_->inside >= 0) return {false, "You know who they are."}; Town& c = at(player_); if (const DeedResult near = c.approach(who); !near.ok) return near; sync();
  const Person p = c.P(who); Stranger* s = nullptr; for (Stranger& q : vigil_->strangers) if (q.soul == p.soul) s = &q; const Id me = c.player_; const std::string n = p.given, you = c.P(me).given; if (c.asleep(p)) return {false, n + " is asleep."};
  const int day = static_cast<int>(now_ / kDay); if (s->met && s->day == day) return {false, "You have had today's. " + n + " says there's no hurry."}; if (s->met >= kMeetings) return {false, "They have told you everything they can. The rest you will have to do yourselves."};
  std::string t; int together = 0; for (const Outing& o : near_->outings) together += o.town == player_ && o.who == who && o.state == OutingState::Kept;
  switch (s->met) {
    case 0: t = "\"You don't know me, do you,\" they say. \"No. It's all right. I saw the light come on, and I thought, well, somebody's paid for that.\" They hold out a hand. \"I'm " + n + ". " + (p.partner == me ? "We're married. I'm only going to say it the once, and then you needn't do anything about it." : c.P(me).mother == who || c.P(me).father == who ? "I'm your " + std::string(p.female ? "mother" : "father") + ". You needn't do anything about it today." : p.mother == me || p.father == me ? "You're my " + std::string(c.P(me).female ? "mother" : "father") + ". You are, though." : "We're friends. We were quite good at it.") + "\""; break;
    case 1: t = p.soul == life_->tie ? "\"I knew you from the start,\" says " + n + ". \"Before anybody else here did. You were a great deal of trouble. I'm telling you that first, so that you'll believe the rest.\"" : "\"You used to ask how I was before you asked me for anything,\" says " + n + ". \"Every time. I don't think you knew you did it. You did it just now.\""; break;
    case 2: { const std::string q = c.quirk(p, 0); t = "\"There's a thing I do,\" says " + n + ". \"You noticed it before I did. I won't tell you. You'll see it.\"" + (q.empty() ? "" : "\n\nYou do, after a while. " + n + " " + low(q) + ". You laugh before you know why it's funny."); break; }
    case 3: t = together ? "\"We had " + (together == 1 ? std::string("one good evening") : count(together) + " good evenings") + ",\" says " + n + ". \"I've been counting. I can tell you them. You'll have to take my word for how funny you were.\"" : "\"We kept meaning to do things,\" says " + n + ". \"We'd say we must. I've been thinking that now we could just do them, and they'd be the first time for both of us, near enough.\""; break;
    default: t = "\"You don't have to get it back,\" says " + n + ". \"I've still got it. I can hold it for both of us. I only wanted to know if you'd like me, if you met me. People don't usually get to find out.\""; break;
  }
  ++s->met; s->day = day; { Rel& k = c.rel(me, who); k.familiarity = clampf(k.familiarity + 12, 0, 100); add(k.affection, 8); add(k.trust, 6); k.lastMetDay = day; } { Rel& k = c.rel(who, me); add(k.affection, 3); add(k.trust, 3); k.lastMetDay = day; }
  { Person& q = c.P(who); q.mood = clampf(q.mood + 8, -100, 100); q.social = clampf(q.social + 20, 0, 100); } if (s->met == kMeetings) { Lamplighter w(*this); w.note(c.fullName(who) + " has told you everything they can about the two of you. The rest is new."); } c.advance(30); sync(); return {true, t};
}

// What they say first, when it is about the Spire.
std::string Town::spireTalk(const Person& p) const {
  if (!vigil_ || vigil_->stage == SpireStage::Lit || player_ < 0 || p.player || p.act.kind == Act::Jail) return "";
  const Vigil& v = *vigil_; const int day = today(); const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 53u + static_cast<uint64_t>(day)); const std::string you = P(player_).given;
  if (const Stranger* s = v.stranger(p.soul)) { if (s->met == 0) return you + ". Oh. No, don't look like that. It's all right. Come and sit down."; if (s->met < kMeetings || h % 3 == 0) return p.partner == player_ ? "Good morning. I'm your " + std::string(p.female ? "wife" : "husband") + ". I've decided I'm going to enjoy saying it." : "It's me again. " + p.given + ". You're doing very well."; }
  if (v.friend_ == p.soul) return "I know what it needs. Up there. I've been thinking about it, and I want to talk to you before I lose my nerve.";
  if (v.end == SpireEnd::Friend && v.gave == p.soul && h % 2 == 0) { const Id a = localOf(v.gone); if (a >= 0) return P(a).alive ? "There's somebody called " + P(a).given + " who keeps being kind to me. I said I was sorry. They said I'd be worth the wait." : "People keep telling me about " + P(a).given + ". They sound lovely. I'd have liked to have met them."; }
  const Loss* l = v.lost(p.soul); if (l && !l->given && day - l->day < 20 && h % 2 == 0) { const Id a = l->about >= 0 ? localOf(l->about) : None; return lossSays(l->kind, a >= 0 ? P(a).given : "somebody", h >> 8); }
  const bool child = age(p) < 12;
  if (!v.lit() && day - v.dark < 6 && h % 3 == 0) return child ? "It didn't come on. I waited up. I wasn't meant to." : h % 2 ? "You saw it, I suppose. Or didn't see it. I don't know how you'd put it." : "I got up twice in the night to look. I don't know what I'd have done if it had been lit. Cried, I think.";
  if (v.stage == SpireStage::Relit && day - v.relit < 6 && h % 3 == 0) return child ? "It came back! I said it would. I said it every night." : h % 2 ? "Did you see it? I stood in the road in my nightshirt. So did everybody. We all pretended we'd come out for something." : "It's back, and nobody did it. I've decided I like it better that way.";
  return "";
}

// What it looks like from far off, and close to, now that it has gone out or come back.
std::string Region::spireLook(bool seen) const {
  const Vigil& v = *vigil_; if (v.stage == SpireStage::Lit) return "";
  if (v.stage != SpireStage::Relit) return std::string("A thin old tower on a rise, standing out of the mist like a mast. There used to be a light in it every night. There isn't now, and you keep looking at the place where it was.") + (seen ? (v.climbed ? " There is a stair in it that goes all the way up. You don't think it was always there." : " The door is open. You don't remember it having a door.") : "");
  return std::string("A thin old tower on a rise, standing out of the mist like a mast. There is a light in it every night.") + (v.end == SpireEnd::Own ? " You were the one who lit it, and you can't say what with. It is a kind color." : v.end == SpireEnd::Friend ? " You know what it burns. You were told it on the stair." : " It is made of a great many small things, and it flickers, as if they were talking.") + (seen && v.end != SpireEnd::Many ? " Nobody else has found the stair." : "");
}

bool Region::vigilSound() const {
  const Vigil& v = *vigil_; if (v.stage > SpireStage::Relit || v.end > SpireEnd::Many || v.heard.size() > towns_.size() || v.losses.size() > 1000 || v.strangers.size() > 100 || v.willing.size() > 5000 || v.asked.size() > 5000 || v.notes.size() > 1000) return false;
  const auto real = [&](int32_t s) { return s >= 0 && s >> 20 < size() && (s & 0xfffff) < static_cast<int32_t>(town(s >> 20).people_.size()); }; const auto maybe = [&](int32_t s) { return s == -1 || s == kPlayerSoul || real(s); };
  const auto day = [&](int32_t d) { return d >= -1 && d < now_ / kDay + kDaysPerYear; };
  if (!day(v.dark) || !day(v.known) || !day(v.relit) || !day(v.offered) || !maybe(v.gave) || !maybe(v.gone)) return false;
  if ((v.friend_ >= 0 || v.about >= 0) && (!real(v.friend_) || !real(v.about))) return false;
  if (v.friend_ < -1 || v.about < -1) return false;
  for (const Loss& l : v.losses) if (!real(l.soul) || (l.about != -1 && !real(l.about)) || l.kind >= LossKind::Count || !day(l.day)) return false;
  for (const Stranger& s : v.strangers) if (!real(s.soul) || s.met > kMeetings || !day(s.day)) return false;
  for (int32_t s : v.willing) if (!real(s)) return false;
  for (const SpireAsk& a : v.asked) if (!real(a.soul) || !day(a.day)) return false;
  for (const SpireNote& n : v.notes) if (!day(n.day)) return false;
  return true;
}

}  // namespace hz
