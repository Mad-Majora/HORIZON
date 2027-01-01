// Who people pray to. Nine Deities, nine Devils who want the same things by a worse road,
// and the gap between what somebody says in the temple and what they leave out at night.
#include "horizon/region.h"
#include <algorithm>

namespace hz {

int Town::patron() const {
  const uint64_t s = mix64(seed_ ^ 0x4741544fULL); const bool usual = s % 10 < 6;
  if (usual) switch (living_) {
    case Living::Farming: return lore::Green; case Living::Fishing: return lore::Tide; case Living::Mining: return lore::Anvil;
    case Living::Logging: return lore::Hearth; case Living::Herding: return lore::Shield; default: return lore::Lamp;
  }
  return static_cast<int>((s >> 8) % static_cast<uint64_t>(lore::kPairs));
}

int Town::shownGod(const Person& p) const { return p.god % lore::kPairs; }

// At sixteen people carry their own lamp to the temple, and choose whose it is.
void Town::chooseGod(Person& p) {
  float w[lore::kPairs]; for (float& x : w) x = 0.7f;
  w[patron()] += 1.6f; w[shownGod(p)] += 2.4f;
  w[lore::Lamp] += std::max(0.0f, p.trait[Honesty] + p.trait[Openness]) * 0.9f; w[lore::Hearth] += std::max(0.0f, p.trait[Kindness]) * 1.6f + (p.children.empty() ? 0.0f : 0.8f);
  w[lore::Shield] += std::max(0.0f, p.trait[Courage]) * 1.6f; w[lore::Green] += std::max(0.0f, p.trait[Kindness]) * 0.7f; w[lore::Scale] += std::max(0.0f, p.trait[Honesty]) * 1.2f;
  w[lore::Tide] += std::max(0.0f, p.trait[Openness]) * 1.0f; w[lore::Page] += std::max(0.0f, p.trait[Openness]) * 0.8f; w[lore::Anvil] += std::max(0.0f, p.trait[Diligence]) * 1.4f; w[lore::Quiet] += std::max(0.0f, p.trait[Worry]) * 1.0f;
  if (p.business >= 0) switch (B(p.business).kind) {
    case BizKind::Farm: case BizKind::Pasture: case BizKind::Mill: case BizKind::Apothecary: w[lore::Green] += 2; break;
    case BizKind::Bakery: case BizKind::Butcher: case BizKind::Tavern: w[lore::Hearth] += 2; break;
    case BizKind::Fishery: w[lore::Tide] += 2.5f; break;
    case BizKind::Store: case BizKind::Hall: w[lore::Scale] += 2; break;
    case BizKind::Watch: w[lore::Shield] += 2.5f; break;
    case BizKind::Temple: w[lore::Lamp] += 1.5f; w[lore::Quiet] += 1; break;
    case BizKind::School: w[lore::Page] += 2.5f; break;
    default: w[lore::Anvil] += 2; break;
  }
  float sum = 0; for (float x : w) sum += x;
  float r = rng_.unit() * sum; int g = 0; while (g < lore::kPairs - 1 && r >= w[g]) r -= w[g++];
  // Decent people sometimes pray to the other one. Most of them have a reason.
  const float tempted = 0.018f + std::max(0.0f, p.trait[Ambition]) * 0.05f + std::max(0.0f, -p.trait[Honesty]) * 0.05f + std::max(0.0f, p.trait[Worry]) * 0.02f;
  p.god = static_cast<uint8_t>(rng_.chance(tempted) ? lore::mirrorOf(g) : g);
}

// What an hour of it does for somebody depends on who they are talking to.
void Town::prayed(Person& p, float hours) {
  switch (shownGod(p)) {
    case lore::Lamp: p.mood = clampf(p.mood + 3 * hours, -100, 100); break;
    case lore::Hearth: if (p.household >= 0) for (Id m : houseOf(p).members) if (m != p.id) { Rel& r = rel(p.id, m); r.affection = clampf(r.affection + 0.6f * hours, -100, 100); } break;
    case lore::Shield: for (Rel& r : p.rels) r.fear *= 1 - 0.05f * std::min(1.0f, hours); break;
    case lore::Green: if (p.illness <= 0) p.health = std::min(100.0f, p.health + 0.5f * hours); break;
    case lore::Scale: for (Rel& r : p.rels) if (r.trust < 0) r.trust *= 1 - 0.04f * std::min(1.0f, hours); break;
    case lore::Tide: p.joy = clampf(p.joy + 5 * hours, 0, 100); break;
    case lore::Page: p.social = clampf(p.social + 4 * hours, 0, 100); break;
    case lore::Anvil: p.rest = clampf(p.rest + 3 * hours, 0, 100); break;
    default: for (Memory& m : p.memories) if (m.feeling < -0.3f) m.strength *= 1 - 0.02f * std::min(1.0f, hours); break;
  }
}

std::string Town::faithTalk(const Person& p, bool trusted) const {
  const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 613u + 17u); const int a = age(p), g = shownGod(p); const lore::Pair& q = lore::kPair[g];
  if (a < 7) return "We do all Nine at bedtime, in one breath. Solenne-Orrun-Thalvor-Wennet-Corvane-Maren-Ithrane-Dorrim-Nehela goodnight.";
  if (a < 16) return s % 2 ? "When I'm sixteen I get to carry my own lamp to the temple. I haven't decided who it's for. Everybody keeps telling me." : "My mother says " + std::string(q.deity) + ". I like the other ones too. I don't think you're supposed to have a list.";
  if (trusted && lore::isDevil(p.god)) {
    static const char* const why[] = {
      "I told a lie once that kept four people safe. I still light something for it, and it isn't a lamp.", "Everyone prays to stay. Somebody ought to listen to the ones who want to go.", "I was beaten in the road when I was young. Courage didn't help. Being angry did.",
      "I've been hungry. You'd be surprised who listens, when you've been hungry.", "I made a bargain. It was a fair one, as far as I've read. I haven't read all of it.", "The sea has my brother. If it won't give him back, I'd like a word with whoever runs it.",
      "There are books the temple won't talk about. I only want to know why.", "They laughed at what I made. One more spark, and they won't.", "I know who I want back. Don't tell me it's wrong. I know it's wrong."};
    return "You'll not repeat this. In the temple I say " + std::string(q.deity) + ". At home I leave a coin out for " + lore::godFull(lore::mirrorOf(g)) + ". " + why[g];
  }
  static const char* const own[][2] = {
    {"You tell the truth, you get up early, and you hope. That's most of it.", "I light one in the window and say what I did wrong that day. Some days it's a long one."},
    {"If there's bread and everybody came home, I've nothing to ask for.", "He's in the oven and he's round the table. I don't need a temple to find him, but they've got better singing."},
    {"I ask to be brave, and then I ask not to need it.", "Dame Isaude prayed to him, they say, before the bridge. She asked him for a better ladle."},
    {"She's in the ground and in the cradle. I thank her twice a year and grumble the rest.", "You put seed in the dirt and walk away. If that isn't praying, what is?"},
    {"A promise is a promise. If I'm ever not sure, that's who I think is watching.", "He likes a straight measure. So do I."},
    {"Luck, mostly. I don't like to say it that way in front of the priest.", "For everyone I know who's on a road tonight."},
    {"I was taught my letters by somebody who asked her first. I've done the same with mine.", "Think before you open your mouth. That's the whole of it, and I've never managed it."},
    {"Do the work properly when nobody's looking. That's the prayer.", "My hands know it better than I do."},
    {"She'll have me in the end, so I like to keep on good terms.", "I've people up in the yard. She's minding them. I like to ask after them."}};
  std::string t = (s % 4 == 0 ? "All Nine, if you're asking on the temple's behalf. But mostly " : s % 4 == 1 ? "" : s % 4 == 2 ? "Mine's " : "My lamp's for ") + lore::godFull(g) + ". " + own[g][(s >> 6) % 2];
  const int order = [&] { if (powers_) for (const Power& o : powers_->list) if (o.standing && o.kind == PowerKind::Temple) for (int i = 0; i < 3; ++i) if (o.name == lore::kOrder[i]) return i; return -1; }();
  if ((s >> 12) % 3 == 0 && order >= 0) t += std::string(" ") + lore::kCreed[order];
  else if ((s >> 12) % 3 == 1) t += p.trait[Sociability] > 0 ? " And then there's the gossip afterwards. I'd go for that alone." : " I'd go more often if people didn't talk so much after.";
  else if ((s >> 16) % 3 == 0) t += std::string(" Nobody says it out loud, but there's folk who light one for ") + q.devil + " as well. Same wish. Worse road.";
  return t;
}

}  // namespace hz
