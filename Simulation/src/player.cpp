// The player is a citizen like any other. What they do becomes events that
// people witness, judge, remember and repeat.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

void Town::renamePlayer(const std::string& given, const std::string& family) { if (player_ >= 0) { P(player_).given = given; P(player_).family = P(player_).born = family; P(player_).house = static_cast<int16_t>(familyIndex(family)); } }  // take an old name and you take its quarrels

DeedResult Town::goTo(Id place) {
  if (player_ < 0 || place < 0 || place >= static_cast<Id>(places_.size())) return {false, "There is nowhere to go."};
  Person& me = P(player_); if (me.away) return {false, "You are not in " + name_ + "."};
  int mins = travelMinutes(me.act.place, place);
  if (me.act.place != place) {
    std::vector<Id>& o = L(me.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me.id), o.end());
    L(place).occupants.push_back(me.id); me.from = me.act.place; me.departT = now_; me.arriveT = now_ + mins; me.act.place = place;
    advance(mins);
  }
  return {true, ""};
}

bool Town::placePlayer(Id place) {
  if (place < 0) { placed_ = false; return true; }
  if (player_ < 0 || place >= static_cast<Id>(places_.size()) || P(player_).away || !P(player_).inTown) return false;
  Person& me = P(player_); placed_ = true;
  if (me.act.place != place) { std::vector<Id>& o = L(me.act.place).occupants; o.erase(std::remove(o.begin(), o.end(), me.id), o.end()); L(place).occupants.push_back(me.id); me.act.place = place; }
  me.from = None; me.departT = me.arriveT = now_;
  return true;
}

DeedResult Town::approach(Id target) {
  if (player_ < 0 || target < 0 || target >= static_cast<Id>(people_.size()) || target == player_) return {false, ""};
  if (P(player_).away) return {false, "You are not in " + name_ + "."};
  for (int i = 0; i < 6; ++i) {  // they may be on the move, so follow
    const Person& q = P(target);
    if (!q.alive) return {false, q.given + " is dead."};
    if (!q.inTown) return {false, q.given + (q.away ? " is away on a journey." : " is not in " + name_ + ".")};
    if (placed_) { if (q.arriveT <= now_) placePlayer(q.act.place); return {true, ""}; }  // in the street, the player's own place is where it happens
    if (q.arriveT > now_) { advance(static_cast<int>(q.arriveT - now_)); continue; }
    if (P(player_).act.place == q.act.place) return {true, ""};
    goTo(q.act.place);
  }
  return {P(player_).act.place == P(target).act.place, "They kept moving, and you lost them."};
}

std::string Town::talk(Id target, Topic topic, Id about) {
  if (target < 0 || target >= static_cast<Id>(people_.size())) return "";
  if (about >= static_cast<Id>(people_.size())) about = None;
  if (player_ < 0) return say(target, topic, about);
  DeedResult r = approach(target);
  if (!r.ok) return r.text;
  Person& q = P(target);
  if (asleep(q)) return "(" + q.given + " is asleep. You could wake them, but it would not start well.)";
  if (q.act.kind == Act::FightFire && q.arriveT <= now_) return "Not now! Grab a bucket!";
  std::string t = say(target, topic, about);
  if (topic == Topic::News) { int i = newsFor(q); if (i >= 0) q.memories[static_cast<size_t>(i)].toldPlayer = true; }
  Rel& x = rel(target, player_); Rel& y = rel(player_, target);
  if (x.affection > -20 && topic != Topic::Greeting && topic != Topic::Farewell) {
    float c = compat(q, P(player_)), gain = std::max(0.2f, 1.3f + c * 1.2f + q.trait[Sociability] * 0.5f) * (1 - std::max(0.0f, x.affection) / 100);
    if (x.familiarity > 0 && x.lastMetDay == today() && x.familiarity - static_cast<float>(static_cast<int>(x.familiarity / 40) * 40) > 30) gain *= 0.3f;
    x.affection = clampf(x.affection + gain, -100, 100); x.trust = clampf(x.trust + gain * 0.5f, -100, 100); q.social = clampf(q.social + 8, 0, 100);
  }
  x.familiarity = clampf(x.familiarity + 4, 0, 100); y.familiarity = clampf(y.familiarity + 4, 0, 100); x.lastMetDay = y.lastMetDay = today();
  if (topic == Topic::News || topic == Topic::About) gossip(q, P(player_));
  advance(1);
  return t;
}

DeedResult Town::deed(Deed d, Id target, Id about, int amount) {
  if (player_ < 0) return {false, ""};
  if (about >= static_cast<Id>(people_.size())) about = None;
  if (d == Deed::Steal) {
    if (target < 0 || target >= static_cast<Id>(places_.size()) || L(target).business < 0) return {false, "There is nothing worth taking here."};
    if (const DeedResult go = goTo(target); !go.ok) return go;
    Person& me = P(player_);
    float before = houseOf(me).coin; size_t seen = 0; int32_t e = nextEvent_;
    commitTheft(me, target); advance(2);
    if (houseOf(P(player_)).coin <= before && nextEvent_ == e) return {false, "The strongbox is empty."};
    bool jailed = false; for (const Event& ev : events_) if (ev.id > e && ev.kind == Ev::Arrest && ev.a == player_) jailed = true;
    for (const Person& q : people_) if (q.id != player_) for (const Memory& k : q.memories) if (k.event == e && k.blamed == player_) ++seen;
    if (jailed && inRegion_) return {true, "A guard saw everything, and writes your name down. In two days you will have to answer for it in the High Hall, in front of everyone."};
    if (jailed) return {true, "A guard saw everything. The watch takes the coin back as a fine, and word will spread."};
    float got = houseOf(P(player_)).coin - before;
    return {true, "You take " + std::to_string(static_cast<int>(got)) + " coins. " + (seen ? std::to_string(seen) + (seen == 1 ? " person" : " people") + " saw you." : "Nobody saw you. They will wonder who it was.")};
  }
  DeedResult r = approach(target);
  if (!r.ok) return r;
  Person& q = P(target); Person& me = P(player_); Household& mine = houseOf(me);
  const std::string n = q.given; const bool child = ageOn(q, today()) < 14, adult = ageOn(q, today()) >= 18;
  if (asleep(q) && d != Deed::Steal) return {false, n + " is asleep."};
  rel(target, player_); const float aff0 = findRel(target, player_)->affection, c = clampf(compat(q, me) + (magic_ && magic_->shining > static_cast<int32_t>(now_ / 60) ? magic_->shine : 0.0f), -1, 1);
  auto bump = [&](float a, float t, float resp) { Rel& x = rel(target, player_); x.affection = clampf(x.affection + a, -100, 100); x.trust = clampf(x.trust + t, -100, 100); x.respect = clampf(x.respect + resp, -100, 100); x.familiarity = clampf(x.familiarity + 5, 0, 100); x.lastMetDay = today(); };
  auto seenHere = [&](int32_t e) { witness(e, me.act.place); int k = 0; for (Id i : L(me.act.place).occupants) if (i != target && i != player_ && awakeHere(P(i), me.act.place)) ++k; return k; };
  auto spread = [&](int k) { return k == 0 ? std::string(" Nobody else was there.") : " " + std::to_string(k) + (k == 1 ? " other person" : " others") + " saw it."; };
  std::string out; bool ok = true;
  switch (d) {
    case Deed::Compliment: if (q.trait[Worry] > 0.5f && aff0 < 5) { bump(0.5f, -1, 0); out = n + " looks at you sideways, unsure what you want."; } else { bump(3 + q.trait[Sociability], 0.5f, 0); q.mood = clampf(q.mood + 4, -100, 100); out = n + (q.trait[Kindness] > 0 ? " laughs and tells you to stop, clearly pleased." : " grunts, but stands a little taller."); } break;
    case Deed::Joke: if (rng_.unit() < 0.55f + c * 0.3f + q.mood * 0.002f) { bump(4, 1, 0); q.joy = clampf(q.joy + 10, 0, 100); out = n + " snorts with laughter."; } else { bump(-2, 0, -1); out = "The joke dies in the air. " + n + " waits for it to be over."; } break;
    case Deed::Insult: { int32_t e = happen(Ev::Insult, player_, target, me.act.place, 0, 0); bump(-14, -6, -4); int k = seenHere(e); const Culture from = cultureOf(q.folk); const std::string word = waysOf(from).insult;
      out = "You call them " + std::string(from == Culture::Shadowvale ? "somebody nobody will call back" : from == Culture::Qairi ? "a slow pupil" : from == Culture::Everton ? "quick" : "a " + word) + ". " + n + (from == Culture::Genas ? " was in chains, or knows somebody who was. You should not have said that." : q.trait[Courage] > 0.3f ? " steps closer. \"Say that again.\"" : q.trait[Kindness] < -0.2f ? " gives it back to you, twice as sharp." : " goes red and says nothing.") + spread(k);
      if (from == Culture::Genas && q.trait[Courage] > -0.3f && ageOn(q, today()) >= 16 && q.act.kind != Act::Jail) { brawl(me, q); bump(-12, -8, 0); out += me.injury > P(target).injury ? " They hit you before you have finished the word." : " They come at you, and you are ready for it."; P(player_).injury = 0; } break; }
    case Deed::Gift: { float g = static_cast<float>(std::max(1, amount)); if (mine.coin < g) return {false, "You do not have that much."};
      mine.coin -= g; houseOf(q).coin += g; float poor = houseOf(q).coin < 80 ? 2.2f : houseOf(q).coin > 500 ? 0.5f : 1.0f;
      int32_t e = happen(Ev::Gift, player_, target, me.act.place, g, 1); bump(std::min(18.0f, 2 + g * 0.35f * poor), 3 * poor, 2); int k = seenHere(e);
      out = (poor > 2 ? n + " stares at the coins. \"You don't know what this means.\"" : poor < 1 ? n + " takes it with a raised eyebrow. They hardly need it." : n + " thanks you, a little surprised.") + spread(k); break; }
    case Deed::Flirt: if (!adult) return {false, "No."};
      if (me.partner >= 0 && me.partner != target && awakeHere(P(me.partner), me.act.place)) { Rel& x = rel(me.partner, player_); x.affection = clampf(x.affection - 14, -100, 100); x.trust = clampf(x.trust - 16, -100, 100); advance(2); return {false, P(me.partner).given + " is standing right there."}; }
      if (q.partner == player_) { bump(2, 1, 0); q.joy = clampf(q.joy + 6, 0, 100); out = n + " tells you not here, and does not move away."; }
      else if (q.partner >= 0) { bump(-3, -3, -3); out = n + " smiles politely and mentions " + P(q.partner).given + "."; }
      else if (aff0 < 8 || c < -0.1f) { bump(-2, -1, 0); out = n + " pretends not to have heard."; }
      else { bump(3, 1, 0); Rel& x = rel(target, player_); x.attraction = clampf(x.attraction + 6 + c * 8, 0, 100); out = x.attraction > 40 ? n + " holds your gaze a moment longer than they need to." : n + " looks away, smiling."; } break;
    case Deed::HelpWork: {
      if (q.act.kind != Act::Work || q.arriveT > now_ || q.business < 0) return {false, n + " is not working right now."};
      Business& b = B(q.business); advance(90); Person& qq = P(target); happen(Ev::Helped, player_, target, b.place, 0, 0); bump(6, 4, 7); float pay = b.coin > 60 ? 6.0f : 0.0f; if (pay > 0) { b.coin -= pay; houseOf(P(player_)).coin += pay; }
      P(player_).skill[static_cast<int>(b.kind)] += 0.6f; out = "You work beside " + qq.given + " for an hour and a half. " + (pay > 0 ? "They press six coins into your hand." : "They cannot pay you, and you can see it bothers them."); break; }
    case Deed::Threaten: { if (child) return {false, "You think better of it."}; int32_t e = happen(Ev::Threat, player_, target, me.act.place, 0, 2); Rel& x = rel(target, player_); x.fear = clampf(x.fear + 35 - q.trait[Courage] * 30, 0, 100); int k = seenHere(e); out = (q.trait[Courage] > 0.3f ? n + " does not move an inch." : n + " backs away from you.") + spread(k); break; }
    case Deed::Fight: { if (ageOn(q, today()) < 16) return {false, "You think better of it."}; brawl(me, q); int k = 0; for (Id i : L(me.act.place).occupants) if (i != target && i != player_ && awakeHere(P(i), me.act.place)) ++k; bool won = q.injury > me.injury; bump(-20, -20, 0); out = (won ? n + " goes down hard." : "It goes badly for you. " + n + " leaves you in the dirt.") + spread(k); me.injury = 0; break; }
    case Deed::Rumour: { if (about < 0 || about == target) return {false, "About whom?"}; if (findRel(target, about) && findRel(target, about)->affection > 45) { bump(-10, -12, -6); out = "\"" + P(about).given + "? I don't believe you,\" says " + n + ". \"And I'll remember you said it.\""; break; }
      int32_t e = happen(Ev::Rumour, None, about, me.act.place, 0, 1); learn(q, e, about, player_, 1, 0.85f); out = n + " leans in. \"Is that so?\" By tomorrow it will not only be " + n + " who has heard it."; break; }
    case Deed::AskWork: {
      if (q.business < 0) return {false, n + " has no work to offer."};
      Business& b = B(q.business); if (b.owner != target) return {false, "That would be up to " + (b.owner >= 0 ? P(b.owner).given : std::string("whoever takes over")) + ", " + n + " says."};
      if (me.business == b.id) return {false, "You already work here."};
      if (static_cast<int>(b.staff.size()) >= b.slots + 1 || (!b.civic && b.coin < 80)) return {false, "\"I can't take anyone on just now,\" says " + n + "."};
      if (aff0 < -10) return {false, "\"You? No,\" says " + n + "."};
      if (me.business >= 0) leaveJob(player_, Ev::Quit);
      hire(player_, b.id); out = "\"Fine. Start tomorrow. Don't be late,\" says " + n + ". You now work at " + b.name + "."; break; }
    case Deed::Apologise: { bool sorry = aff0 < 0; if (!sorry) { out = n + " is not sure what for."; break; } float grace = 0.4f + q.trait[Kindness] * 0.4f; bump(4 + 16 * std::max(0.0f, grace) * rng_.unit(), 2, 2); if (findRel(target, player_)->affection > 0) happen(Ev::Reconciled, player_, target, me.act.place, 0, 0); out = grace > 0.4f ? n + " lets out a breath. \"All right. Thank you for saying it.\"" : n + " hears you out, and does not answer."; break; }
    default: { out = talk(target, Topic::Greeting); return {true, out}; }
  }
  advance(2);
  return {ok, out};
}

TownStats Town::stats() const {
  TownStats s; std::vector<float> coin; float food = 0;
  for (const Person& p : people_) {
    if (p.alive && p.away) ++s.away;
    if (p.alive && p.inTown && p.visitor) ++s.visitors;
    if (!resident(p)) continue;
    int a = ageOn(p, today()); ++s.population; s.avgMood += p.mood; food += p.food;
    if (a < 14) ++s.children; else if (p.business >= 0) ++s.employed; else if (a >= 18 && a < 64) ++s.jobless;
    if (p.illness > 0.2f) ++s.sick;
    if (p.jailUntilDay > today()) ++s.jailed;
    if (p.household >= 0 && houseOf(p).home < 0) ++s.homeless;
  }
  float n = static_cast<float>(std::max(1, s.population)); s.avgMood /= n; s.avgFood = food / n;
  float r = 0; for (const Household& h : households_) if (!h.members.empty() && !h.guest) { coin.push_back(h.coin); r += rations(h); s.coin += h.coin; }
  for (const Business& b : businesses_) for (Good g : {Good::Bread, Good::Vegetables, Good::Fish, Good::Meat}) r += b.stock[static_cast<int>(g)] * goodInfo(g).ration;
  s.foodDays = r / n; std::sort(coin.begin(), coin.end()); if (!coin.empty()) s.medianCoin = coin[coin.size() / 2];
  s.births = births_; s.deaths = deaths_; s.weddings = weddings_; s.arrivals = arrivals_; s.departures = departures_; s.thefts = thefts_;
  return s;
}

}  // namespace hz
