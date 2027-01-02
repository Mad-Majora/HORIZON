// Black dogs. See omen.h.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string weekday(int day) { static const char* const n[] = {"tonight", "tomorrow", "in two days", "in three days", "in four days", "in five days", "in six days", "in seven days"}; return day >= 0 && day < 8 ? n[day] : "in " + std::to_string(day) + " days"; }
bool night(Minute t) { const int h = static_cast<int>(t % kDay) / 60; return h >= 20 || h < 5; }
std::string put(std::string s, const std::string& n) { for (size_t k; (k = s.find('%')) != std::string::npos;) s.replace(k, 1, n); return s; }
// What the road has waiting. Nobody did it.
struct Way_ { const char *follow, *warned, *stayed, *dead, *hurt; };
const Way_ kWays[] = {
  {"It goes out by the gate and along the road to where the bank is steep, and it won't go any further. You put your foot where it is looking, and the edge moves.",
   "% stays in, to please you, and is rather short with you about it. In the morning there is a piece of the road missing, as wide as a cart.",
   "You walk with %, and make them take the inside of the road. Where the bank is steep you hear it go: not loud, like somebody sighing. You both stand and look at the place where the road was. Behind you something turns round, without any footsteps, and goes home.",
   "% went out after supper and didn't come back. They were found below the road, where the bank had given way. Somebody had seen the dog sitting at the edge, looking down.",
   "% fell where the bank had given way, and lay there half the night. They say that something warm lay down next to them."},
  {"It goes down to the stepping stones, and sits at the edge, and looks at the third one. You look at it too. After a while you see that the water is going under it.",
   "% says they have crossed by those stones every week of their life, and then goes round by the bridge, loudly. In the morning there are only two stones.",
   "You make % go the long way, by the bridge, and are told all the way there how much longer it is. From the bridge you both see the stepping stones go under, all at once, as if somebody had pulled them in. % doesn't mention the long way again.",
   "% went to cross by the stepping stones, and didn't come home. They were found a long way down. The dog was seen on the far bank, as if it had been waiting there to meet them.",
   "% went into the water at the stepping stones, and held on to a root until it got light. They say that something had them by the sleeve the whole time. The sleeve is torn."},
  {"It goes along the green lane as far as the big oak, and lies down, not under it, but well to one side. There isn't any wind. The tree is talking to itself.",
   "% takes the other lane, and says that it is for the exercise. In the morning the big oak is lying right across the green lane, with its roots in the air.",
   "Just before the big oak you stop, and start an argument with %. Neither of you can remember afterwards what it was about. The branch comes down in front of you, as thick as a cow. When the leaves have stopped falling, there is a dog on the other side of it, and then there isn't.",
   "% was found under the big oak on the green lane. There hadn't been any wind. The grass next to them was pressed flat, as if something had been lying there.",
   "% was under the big oak when the branch came down, and lay there until the morning. They kept talking to somebody, they say. They thought it was you."}};
constexpr int kWayCount = static_cast<int>(sizeof(kWays) / sizeof(kWays[0]));
const Way_& way(int32_t ref) { return kWays[ref < 0 ? 0 : ref % kWayCount]; }
}  // namespace

struct Houndsman {
  Region& r; Omen& w; Rng d{1};
  explicit Houndsman(Region& region) : r(region), w(*region.omen_) { d.s = w.dice; }
  ~Houndsman() { w.dice = d.s; }
  Houndsman(const Houndsman&) = delete;
  Houndsman& operator=(const Houndsman&) = delete;

  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  void note(const std::string& t) { w.notes.push_back({today(), t}); if (w.notes.size() > 30) w.notes.erase(w.notes.begin()); }
  bool mine() const { return w.soul == kPlayerSoul; }
  Town& home() const { return r.at(mine() ? r.player_ : r.homeOf(w.soul)); }
  Id who() const { return home().localOf(w.soul); }
  const Job* job() const { const Job* j = r.guilds_->find(w.ref); return j && (j->state == JobState::Open || j->state == JobState::Taken) && j->target == w.soul ? j : nullptr; }
  const Scheme* scheme() const { for (const Scheme& s : r.powers_->schemes) if (s.id == w.ref && s.target == w.soul) return &s; return nullptr; }

  // Looks for somebody in the player's town who is in danger already. Failing that, now and then, somebody will be.
  void look() {
    const Town& c = r.at(r.player_); const int day = today(), since = w.ended < 0 ? 1000 : day - w.ended; if (since < 8) return;
    const auto here = [&](int32_t soul) { if (soul == kPlayerSoul) return true; const Id i = soul >= 0 && r.homeOf(soul) == r.player_ ? c.localOf(soul) : None; return i >= 0 && c.resident(c.P(i)) && c.age(c.P(i)) >= 12; };
    for (const Job& j : r.guilds_->jobs) if (j.kind == JobKind::Kill && j.state == JobState::Taken && j.taker != kPlayerSoul && here(j.target) && j.due >= day && d.chance(0.6f)) return come(j.target, Doom::Hand, j.id, std::max(j.due, day + 1));
    for (const Scheme& s : r.powers_->schemes) if (s.plot == Plot::Murder && s.agent != kPlayerSoul && here(s.target) && s.due > day && d.chance(0.6f)) return come(s.target, Doom::Plot, s.id, s.due);
    if (since < 24) return;
    for (const Person& p : c.people_) if (c.resident(p) && p.illness > 0.55f && knows(c, p.id) > 12 && d.chance(0.2f)) return come(p.soul, Doom::Sick, -1, day + 8);
    if (!d.chance(0.05f)) return;
    if (d.chance(0.2f)) return come(kPlayerSoul, Doom::Road, -1, day + 2 + d.below(2));
    std::vector<Id> can; for (const Person& p : c.people_) if (c.resident(p) && c.age(p) >= 16 && c.age(p) < 75 && p.injury < 0.3f && p.jailUntilDay <= day && knows(c, p.id) > 10) can.push_back(p.id);
    if (!can.empty()) { const Id i = can[ix(d.below(static_cast<int>(can.size())))]; come(c.P(i).soul, Doom::Road, -1, day + 2 + d.below(3)); }
  }
  static float knows(const Town& c, Id i) { const Rel* k = c.findRel(i, c.player_); return k ? k->familiarity : 0; }

  void come(int32_t soul, Doom doom, int32_t ref, int32_t due) {
    w.soul = soul; w.doom = doom; w.ref = doom == Doom::Road ? d.below(kWayCount) : ref; w.due = due; w.seen = today(); w.state = DogState::Near; w.known = w.shown = false; w.tried = w.walked = -1; ++w.met;
    const Town& c = home(); const std::string n = mine() ? "" : c.fullName(who());
    w.opening = mine() ? "There is somebody behind you. You stop, and they stop.\n\nIt isn't somebody. It is a dog, a black one, as high as your hip, standing in the middle of the street. It doesn't growl and it doesn't wag. It looks at you as if it were sorry for you, or as if you were late.\n\nWhen you walk on, you can hear that it has no footsteps."
                       : w.met % 3 == 1 ? n + " goes past you on the way home, and says good night. A black dog is walking behind them.\n\nIt is a big dog, and it isn't thin, and it isn't anybody's. It keeps four paces back. When they stop to find their key, it stops. They don't look round. You don't think they can hear it, because when you listen, you can't either.\n\nIn the morning people will say that you shouldn't have looked."
                       : w.met % 3 == 2 ? "You see the dog first. It is sitting in the road outside " + n + "'s house, facing the door, like something that has been delivered. It is black, and as high as your hip.\n\nA light is going from room to room upstairs. The dog's head follows it.\n\nYou say something to it, quietly. It looks at you, politely, and goes back to the door."
                       : n + " is coming across the square with a bag of onions. A black dog is walking beside them, keeping step.\n\nYou ask whose it is. \"Whose is what?\" says " + n + ", and looks down, on the wrong side.\n\nYou say that it's nothing. You say good night. You stand there for some time after they have both gone in.";
    note(mine() ? "A black dog was walking behind you tonight." : "A black dog was walking behind " + n + " tonight.");
  }
  void end(DogState s, const std::string& t) { w.state = s; w.ended = today(); w.turned += s == DogState::Turned; w.fell += s == DogState::Fell; note(t); }

  // Every hour while it is about: has it happened, or has it passed?
  void watch() {
    Town& c = home(); const Id i = who(); if (i < 0) { end(DogState::Gone, "Nobody has seen the black dog again."); return; }
    Person& p = c.P(i); const std::string n = mine() ? "You" : c.fullName(i); const int hour = static_cast<int>(r.now_ % kDay) / 60;
    if (!p.alive) { end(DogState::Fell, n + " is dead. Somebody saw the dog lying outside until it got light, and then it got up and went."); return; }
    switch (w.doom) {
      case Doom::Hand: if (!job()) end(DogState::Gone, mine() ? "The dog has stopped following you. Whatever it was waiting for has come and gone." : "The dog has stopped following " + n + ". They are alive, and a little surprised about it."); return;
      case Doom::Plot: if (!scheme()) end(DogState::Gone, mine() ? "The dog has stopped following you." : "The dog has stopped following " + n + ". Something went wrong for somebody, and right for them."); return;
      case Doom::Sick: if (p.illness < 0.15f) end(DogState::Gone, n + " is out of bed. The dog has gone from the step."); else if (today() > w.due) end(DogState::Gone, "The dog has gone from " + n + "'s step. They are still ill, and still here."); return;
      default: break;
    }
    if (today() < w.due || hour < 20) return;
    if (mine()) {
      if (r.depths_->inside >= 0) return;
      const bool out = r.outside_ || p.away || p.act.place < 0 || c.L(p.act.place).outdoor; if (!out) { end(DogState::Turned, "You stayed in. Late in the evening a chimney came down across the street, just where you would have been walking. In the morning there were paw marks in the soot, all the way round it."); return; }
      p.injury = clampf(p.injury + 0.45f, 0, 0.9f); p.health = std::max(12.0f, p.health - 30); end(DogState::Fell, "A chimney came down in the dark, and some of it came down on you. When you could see again the dog was sitting beside you. It stayed until you could hear people running, and then it wasn't there."); return;
    }
    if (!c.resident(p)) { if (today() > w.due + 3) end(DogState::Gone, "Nobody has seen the black dog again."); return; }
    if (d.chance(0.6f)) { c.die(p); end(DogState::Fell, put(way(w.ref).dead, n)); }
    else { p.injury = clampf(p.injury + 0.6f, 0, 0.9f); p.health = std::max(10.0f, p.health - 35); end(DogState::Fell, put(way(w.ref).hurt, n)); }
  }

  // The player has changed it. What happens to whoever meant it is up to them.
  void avert(const std::string& t) {
    Town& c = home(); const Id i = who();
    if (w.doom == Doom::Hand) { if (job()) r.callOff(w.ref); } else if (w.doom == Doom::Plot) { std::vector<Scheme>& l = r.powers_->schemes; l.erase(std::remove_if(l.begin(), l.end(), [&](const Scheme& s) { return s.id == w.ref; }), l.end()); }
    else if (w.doom == Doom::Sick && i >= 0) { Person& p = c.P(i); p.illness = std::max(0.05f, p.illness - 0.4f); }
    if (i >= 0 && !mine() && c.player_ >= 0) { Rel& k = c.rel(i, c.player_); k.affection = clampf(k.affection + 14, -100, 100); k.trust = clampf(k.trust + 20, -100, 100); k.familiarity = clampf(k.familiarity + 8, 0, 100); }
    end(DogState::Turned, t);
  }
};

void Region::openOmen(uint64_t seed) { omen_ = std::make_unique<Omen>(); omen_->dice = mix64(seed ^ 0x444f4753ULL); for (auto& t : towns_) t->omen_ = omen_.get(); }
void Region::omenHourly(int hour) {
  if (player_ < 0) return;
  if (omen_->state == DogState::Near) { Houndsman(*this).watch(); return; }
  if (hour != 21 || life_->origin >= Origin::Count || outside_ || depths_->inside >= 0 || now_ / kDay - life_->began < 5) return;
  const Town& c = town(player_); if (c.P(c.player_).away || c.P(c.player_).jailUntilDay > c.today()) return; Houndsman(*this).look();
}

std::string Region::dogRefusal() const {
  const Omen& w = *omen_; if (w.state != DogState::Near) return "There is no dog."; if (player_ < 0 || outside_ || depths_->inside >= 0) return "Not from here.";
  if (w.soul != kPlayerSoul && homeOf(w.soul) != player_) return "It is in " + town(homeOf(w.soul)).name() + ", and so are they.";
  return "";
}

std::string Region::dogText() const {
  const Omen& w = *omen_; if (w.state != DogState::Near || player_ < 0) return ""; const int left = w.due - static_cast<int>(now_ / kDay); const bool me = w.soul == kPlayerSoul; const Town& c = town(me ? player_ : homeOf(w.soul)); const Id i = c.localOf(w.soul); if (i < 0) return ""; const std::string n = c.P(i).given;
  if (!w.known) return me ? "It is following you. You could turn round, one night, and follow it." : "It is following " + n + ". People say that means something is coming. You could follow it one night, and see where it goes.";
  switch (w.doom) {
    case Doom::Hand: return "Somebody has been paid to kill " + (me ? std::string("you") : n) + ". It will be " + weekday(std::max(0, left)) + ", or sooner.";
    case Doom::Plot: return "Somebody powerful wants " + (me ? std::string("you") : n) + " dead. It will be " + weekday(std::max(0, left)) + ".";
    case Doom::Sick: return n + " is more ill than they have told anybody.";
    default: return me ? "Don't be out of doors when it gets dark " + weekday(std::max(0, left)) + "." : n + " shouldn't be on the road when it gets dark " + weekday(std::max(0, left)) + ".";
  }
}

DeedResult Region::followDog() {
  sync(); if (const std::string no = dogRefusal(); !no.empty()) return {false, no}; if (!night(now_)) return {false, "Nobody sees it by day. Wait until after eight."};
  if (omen_->walked == static_cast<int>(now_ / kDay)) return {false, "You have lost it for tonight."};
  omen_->walked = static_cast<int>(now_ / kDay);
  std::string t; { Houndsman h(*this); Omen& w = *omen_; const bool me = h.mine(); Town& c = h.home(); const Id i = h.who(); if (i < 0) return {false, "You can't find it."}; const std::string n = c.P(i).given; t = me ? "You turn round, and walk towards it. It waits until you are nearly there, and then it goes ahead of you, not fast. " : "You wait across the street from " + n + "'s door. After a while the dog gets up, and looks at you, and goes. ";
    switch (w.doom) {
      case Doom::Hand: case Doom::Plot: {
        int32_t by = -1; if (w.doom == Doom::Hand) { if (const Job* j = h.job()) by = j->taker; } else if (const Scheme* s = h.scheme()) by = s->agent; const int bt = by >= 0 && by != kPlayerSoul ? homeOf(by) : -1; const Id b = bt >= 0 ? town(bt).localOf(by) : None;
        t += b >= 0 && bt == player_ ? "It stops at the house where " + c.fullName(b) + " lives, and sits down facing the door. Through the shutter you can see them at the table. They are sharpening something small, and they are taking care over it." : "It stops at the gate, and stands looking up the road, the way you look for somebody who is expected. "; if (b >= 0 && bt == player_) h.note("The dog sat down outside " + c.fullName(b) + "'s door."); break; }
      case Doom::Sick: t += "It only goes as far as the step. It lies down there, and puts its head on its feet. Inside you can hear " + n + " coughing, and trying to do it quietly, so as not to wake anybody."; break;
      default: t += me ? "It stops under the oldest chimney in the street, and looks up, and looks at you. There isn't anything to see. A little soot comes down." : way(w.ref).follow; break;
    }
    w.known = true; h.note(dogText()); }
  advance(50); return {true, t};
}

DeedResult Region::warnDog() {
  sync(); if (const std::string no = dogRefusal(); !no.empty()) return {false, no}; Omen& w = *omen_; if (w.soul == kPlayerSoul) return {false, "You have been warned."}; const int day = static_cast<int>(now_ / kDay); if (w.tried == day) return {false, "You have said it once today."};
  const int32_t soul = w.soul; Town& c = at(player_); const Id i = c.localOf(soul); if (i < 0) return {false, "They are not here."}; if (const DeedResult near = c.approach(i); !near.ok) return near; sync(); if (w.state != DogState::Near || w.soul != soul) return {false, "It is over."}; const Person& p = c.P(i); const std::string n = p.given; if (c.asleep(p)) return {false, n + " is asleep."};
  c.advance(10); sync(); if (w.state != DogState::Near || w.soul != soul || !c.P(i).alive) return {false, "You are too late."};
  w.tried = day; const Rel* k = c.findRel(i, c.player_); const float heed = 0.15f + (k ? k->trust * 0.006f + k->affection * 0.002f : 0) + 0.25f * p.trait[Worry] + 0.1f * p.trait[Openness] + (w.known ? 0.3f : 0.0f); Houndsman h(*this);
  if (!h.d.chance(clampf(heed, 0.05f, 0.95f))) return {false, h.d.chance(0.4f) ? "\"My mother saw black dogs,\" says " + n + ". \"She saw them every winter. She lived to be ninety.\" They go on with what they were doing, a little faster." : w.known ? "\"I've done it all my life,\" says " + n + ". \"And I'll tell you something else. There isn't a dog. I've looked.\" They have looked, then." : "\"A dog,\" says " + n + ". They laugh, and then they stop. \"What sort of a dog?\" they say, and then, \"No. I've work to do.\""};
  const std::string t = w.doom == Doom::Hand || w.doom == Doom::Plot ? n + " doesn't ask you how you know. They are on the next cart, with one bag, and they are gone for three nights. When they come back, somebody has been in their house, and sat in their chair, and given up." : w.doom == Doom::Sick ? "\"It's only a cough,\" says " + n + ", and looks at you, and sits down. \"It isn't, is it?\" You go to the healer's together. The healer says another week would have been too long." : put(way(w.ref).warned, n);
  h.avert("You warned " + c.fullName(i) + ", and they listened. The dog hasn't been back. Nobody will ever be able to prove that there was anything in it."); return {true, t};
}

DeedResult Region::stayBy() {
  sync(); if (const std::string no = dogRefusal(); !no.empty()) return {false, no}; Omen& w = *omen_; if (w.soul == kPlayerSoul) return {false, "You are with yourself already."}; const int32_t soul = w.soul; const int day = static_cast<int>(now_ / kDay), hour = static_cast<int>(now_ % kDay) / 60;
  if (w.doom == Doom::Road && day < w.due) return {false, w.known ? "It won't be today." : "You sit with them for an evening, and nothing happens, and you are both a little embarrassed."};
  if (hour < 17) return {false, "Come back in the evening. It won't be by daylight."};
  Town& c = at(player_); const Id i = c.localOf(soul); if (i < 0) return {false, "They are not here."}; if (const DeedResult near = c.approach(i); !near.ok) return near; sync(); if (w.state != DogState::Near || w.soul != soul || !c.P(i).alive) return {false, "You are too late."};
  const std::string n = c.P(i).given; std::string t; float hurt = 0;
  { Houndsman h(*this);
    if (w.doom == Doom::Hand || w.doom == Doom::Plot) { const bool fight = h.d.chance(0.4f); hurt = fight ? h.d.range(0.15f, 0.4f) : 0; t = fight ? "You are both nearly asleep when the latch lifts. You are across the room before you have decided anything. There is a knife, and a chair, and a great deal of noise, and then there is only the door, swinging, and " + n + " holding a lamp. You are bleeding, though not as much as you might be." : "Somebody tries the latch a little after two, and finds that the lamp is lit, and that there are two of you, and that you are looking straight at the door. You hear them think about it. Then you hear them go."; }
    else if (w.doom == Doom::Sick) t = "You sit up with " + n + ". You change the water and open the window and shut it again. Towards morning the breathing changes, and you hold on to the chair, and it is only sleep.";
    else t = put(way(w.ref).stayed, n);
    h.avert("You stayed by " + c.fullName(i) + ", and it didn't happen. The dog hasn't been back."); }
  if (hurt > 0) { Person& me = c.P(c.player_); me.injury = clampf(me.injury + hurt, 0, 0.85f); me.health = std::max(20.0f, me.health - hurt * 40); }
  advance(w.doom == Doom::Road ? 120 : static_cast<int>(kDay - now_ % kDay) + 360); return {true, t};
}

std::string Town::dogTalk(const Person& p) const {
  if (!omen_ || omen_->state == DogState::None || player_ < 0 || p.player || p.act.kind == Act::Jail) return "";
  const Omen& w = *omen_; const int day = today(); const uint64_t h = mix64(static_cast<uint64_t>(p.soul) * 71u + static_cast<uint64_t>(day)); const bool near = w.state == DogState::Near;
  const Id i = w.soul == kPlayerSoul ? player_ : localOf(w.soul); if (i < 0 || (w.soul != kPlayerSoul && w.soul >> 20 != index_)) return "";
  if (near && p.soul == w.soul) return h % 2 ? "People keep looking past me. Not at me. Past me. Is there something on my back?" : "I've slept badly. I keep thinking I've left a door open.";
  if (!near && w.state == DogState::Turned && p.soul == w.soul && day - w.ended < 12) return "I don't know what you saw. I don't want to. Thank you.";
  if ((near ? day - w.seen : day - w.ended) > 9 || h % 4) return "";
  const std::string n = w.soul == kPlayerSoul ? "you" : P(i).given;
  if (near) { static const char* const s[] = {"There's been a dog seen. A black one. I'm not going to say who it was walking behind.", "My grandmother saw one behind my grandfather. She never told him. She told us she never told him.", "It brings it. That's what I was taught. You see the dog because the dog's brought it.", "It doesn't bring anything. It only knows. I think it comes so that nobody has to go alone."}; return age(p) < 12 ? "I saw a dog last night, and it saw me, and it was very polite." : (h >> 9) % 5 == 0 ? "You want to be kind to " + (n == "you" ? std::string("yourself") : n) + " this week. That's all I'll say." : s[(h >> 5) % 4]; }
  return w.state == DogState::Fell ? "So it was true about the dog. I wish somebody had said something. I wish I had." : "They say there was a dog, and then nothing happened. So either it was only a dog, or somebody did something about it.";
}

bool Region::omenSound() const {
  const Omen& w = *omen_; const auto day = [&](int32_t v) { return v >= -1 && v < now_ / kDay + kDaysPerYear; }; if (w.state > DogState::Gone || w.doom >= Doom::Count || w.notes.size() > 1000 || !day(w.seen) || !day(w.due) || !day(w.ended) || !day(w.tried) || !day(w.walked)) return false;
  const bool real = w.soul >= 0 && w.soul >> 20 < size() && (w.soul & 0xfffff) < static_cast<int32_t>(town(w.soul >> 20).people_.size()); if (w.state != DogState::None && w.soul != kPlayerSoul && !real) return false; if (w.state == DogState::Near && w.soul == kPlayerSoul && (player_ < 0 || w.doom == Doom::Sick)) return false;
  for (const OmenNote& n : w.notes) if (!day(n.day)) return false;
  return true;
}

}  // namespace hz
