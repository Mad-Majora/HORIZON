// Relationships, conversation, memory and gossip. Nobody knows anything they
// did not see or were not told, and what they were told may be wrong.
#include "horizon/town.h"
#include <algorithm>

namespace hz {

const Event* Town::findEvent(int32_t id) const {
  const int32_t i = id - eventBase_;
  if (i < 0 || i >= static_cast<int32_t>(eventAt_.size()) || eventAt_[static_cast<size_t>(i)] < 0) return nullptr;
  return &events_[static_cast<size_t>(eventAt_[static_cast<size_t>(i)])];
}

void Town::indexEvents() {
  eventBase_ = events_.empty() ? nextEvent_ : events_.front().id;
  eventAt_.assign(static_cast<size_t>(nextEvent_ - eventBase_), -1);
  foreign_.clear();
  for (size_t i = 0; i < events_.size(); ++i) { eventAt_[static_cast<size_t>(events_[i].id - eventBase_)] = static_cast<int32_t>(i); if (events_[i].origin >= 0) foreign_.push_back(events_[i].id); }
}

const Rel* Town::findRel(Id a, Id b) const {
  for (const Rel& r : P(a).rels) if (r.other == b) return &r;
  return nullptr;
}

float Town::compat(const Person& a, const Person& b) const {
  float d = 0;
  const Trait like[] = {Openness, Honesty, Sociability, Diligence, Ambition};
  for (Trait t : like) d += std::fabs(a.trait[t] - b.trait[t]);
  float warm = (a.trait[Kindness] + b.trait[Kindness]) * 0.32f; if (past_) warm -= past_->grudge(a.house, b.house) * 0.008f;  // whose grandchildren they are
  if (powers_ && a.faction >= 0 && b.faction >= 0) warm += a.faction == b.faction ? 0.12f : powers_->stance(a.faction, b.faction) * 0.0022f;
  float spark = static_cast<float>(mix64(static_cast<uint64_t>(std::min(a.id, b.id)) * 100003u + static_cast<uint64_t>(std::max(a.id, b.id)) + seed_) >> 40) / 16777216.0f - 0.5f;
  return clampf(0.62f - d * 0.24f + warm + spark * 0.9f + (a.hobby == b.hobby ? 0.2f : 0.0f) + (shownGod(a) == shownGod(b) ? 0.05f : 0.0f) + folkWarmth(a, b), -1, 1);
}

bool Town::related(const Person& a, const Person& b) const {
  auto par = [](const Person& x, Id y) { return x.mother == y || x.father == y; };
  if (par(a, b.id) || par(b, a.id)) return true;
  if (customs_ && !customs_->kin.empty() && customs_->sworn(a.soul, b.soul)) return true;
  if (past_) {
    auto up = [&](const Person& x, int32_t f) { for (Id y : {x.mother, x.father}) if (y >= 0 && P(y).forebear >= 0 && past_->siblings(P(y).forebear, f)) return true; return x.forebear >= 0 && past_->siblings(x.forebear, f); };
    if ((a.forebear >= 0 && up(b, a.forebear)) || (b.forebear >= 0 && up(a, b.forebear))) return true;
  }
  if ((a.mother >= 0 && a.mother == b.mother) || (a.father >= 0 && a.father == b.father)) return true;
  for (Id x : {a.mother, a.father}) if (x >= 0) { const Person& q = P(x); if (par(q, b.id)) return true;
    for (Id y : {b.mother, b.father}) if (y >= 0) { const Person& s = P(y); if ((q.mother >= 0 && q.mother == s.mother) || (q.father >= 0 && q.father == s.father)) return true; } }
  for (Id y : {b.mother, b.father}) if (y >= 0 && par(P(y), a.id)) return true;
  return false;
}

// Romance is only ever between adults, and never between relatives.
bool Town::attractedTo(const Person& a, const Person& b) const {
  int d = today(), x = ageOn(a, d), y = ageOn(b, d);
  if (x < 18 || y < 18 || a.visitor || b.visitor || !(b.female ? a.likesWomen : a.likesMen)) return false;
  int young = std::min(x, y), gap = std::abs(x - y);
  return gap <= 4 + (young - 18) / 2 && !related(a, b);
}

Rel& Town::rel(Id a, Id b) {
  Person& p = P(a);
  for (Rel& r : p.rels) if (r.other == b) return r;
  if (p.rels.size() >= 90) {  // forget whoever matters least
    size_t worst = 0; float w = 1e9f;
    for (size_t i = 0; i < p.rels.size(); ++i) {
      const Rel& r = p.rels[i]; const Person& q = P(r.other);
      float v = r.familiarity + std::fabs(r.affection) + std::fabs(r.trust) + r.debt * 5 + (q.id == p.partner || q.player ? 500.0f : 0.0f);
      if (v < w && !related(p, q)) { w = v; worst = i; }
    }
    p.rels.erase(p.rels.begin() + static_cast<std::ptrdiff_t>(worst));
  }
  Rel r; r.other = b; r.affection = compat(p, P(b)) * 8; r.lastMetDay = today();
  p.rels.push_back(r);
  return p.rels.back();
}

int32_t Town::happen(Ev k, Id a, Id b, Id place, float amount, int weight) {
  Event e; e.id = nextEvent_++; e.kind = k; e.t = now_; e.a = a; e.b = b; e.place = place; e.amount = amount; e.weight = static_cast<uint8_t>(weight);
  if (eventAt_.empty()) eventBase_ = e.id;
  eventAt_.push_back(static_cast<int32_t>(events_.size()));
  events_.push_back(e);
  if (a >= 0) learn(P(a), e.id, a, None, 0, 1);
  if (b >= 0 && b != a && k != Ev::Theft && k != Ev::Rumour && k != Ev::Fire) learn(P(b), e.id, a, None, 0, 1);
  return e.id;
}

void Town::witness(int32_t event, Id place) {
  if (place < 0) return;
  const Event e = *findEvent(event);
  std::vector<Id> here = L(place).occupants;
  for (Id i : here) if (i != e.a && i != e.b && awakeHere(P(i), place)) learn(P(i), event, e.a, None, 0, 0.9f);
}

// moral: how people judge whoever did it. harm: how it lands on the other party.
Town::Impact Town::impactOf(Ev k) const {
  switch (k) {
    case Ev::Birth: return {0.1f, 0, 0.7f};       case Ev::Death: return {0, 0, 1.0f};
    case Ev::Wedding: return {0.15f, -0.3f, 0.8f}; case Ev::Betrothal: return {0.05f, -0.2f, 0.5f};
    case Ev::Courting: return {0, 0, 0.35f};      case Ev::Breakup: return {-0.1f, 0.6f, 0.5f};
    case Ev::Quarrel: return {-0.12f, 0.2f, 0.25f}; case Ev::Fight: return {-0.4f, 0.5f, 0.6f};
    case Ev::Theft: return {-0.85f, 0.7f, 0.75f}; case Ev::Arrest: return {-0.3f, 0, 0.6f};
    case Ev::Gift: return {0.45f, -0.5f, 0.22f};   case Ev::Insult: return {-0.25f, 0.35f, 0.3f};
    case Ev::Rescue: return {0.9f, -0.8f, 0.8f};  case Ev::Helped: return {0.35f, -0.4f, 0.3f};
    case Ev::Threat: return {-0.6f, 0.7f, 0.5f};  case Ev::Fire: return {-0.9f, 0.9f, 0.9f};
    case Ev::Elected: return {0.1f, 0, 0.5f};     case Ev::Opened: return {0.15f, 0, 0.4f};
    case Ev::Closed: return {0, 0, 0.4f};         case Ev::Mastery: return {0.25f, 0, 0.35f};
    case Ev::LaidOff: return {0, 0, 0.35f};       case Ev::Rumour: return {-0.45f, 0.5f, 0.5f};
    case Ev::HarvestFailed: case Ev::Fever: return {0, 0, 0.8f};
    case Ev::SpireDark: case Ev::SpireLit: return {0, 0, 0.9f};
    case Ev::Festival: case Ev::HarvestGood: return {0, 0, 0.5f};
    case Ev::FellIll: return {0, 0, 0.35f};       case Ev::Reconciled: return {0.1f, -0.2f, 0.25f};
    case Ev::Repaid: return {0.2f, -0.2f, 0.15f}; case Ev::Arrived: return {0, 0, 0.35f};
    case Ev::Left: return {0, 0, 0.35f};
    case Ev::Joined: return {0, 0, 0.12f};        case Ev::Defected: return {-0.2f, 0, 0.35f};
    case Ev::Alms: return {0.5f, -0.4f, 0.4f};    case Ev::Feast: return {0.35f, 0, 0.45f};
    case Ev::Bribed: return {-0.5f, 0.2f, 0.6f};  case Ev::Extorted: return {-0.6f, 0.7f, 0.6f};
    case Ev::Raided: return {-0.7f, 0.8f, 0.7f};  case Ev::Bought: return {-0.05f, 0, 0.35f};
    case Ev::Strike: return {0.1f, 0.4f, 0.5f};   case Ev::Murdered: return {-1.0f, 1.0f, 1.0f};
    case Ev::Pact: return {0.05f, 0, 0.35f};      case Ev::Seized: return {-0.3f, 0, 0.95f};
    case Ev::Toppled: return {0.3f, 0, 0.95f};
    case Ev::Mauled: return {0, 0.8f, 0.85f};     case Ev::Preyed: return {0, 0.5f, 0.55f};
    case Ev::Trampled: return {0, 0.3f, 0.35f};   case Ev::Faced: return {0.3f, 0, 0.45f};
    case Ev::Fled: return {0, 0, 0.45f};          case Ev::Bounty: return {0.1f, 0, 0.5f};
    case Ev::Slain: return {0.8f, 0, 0.85f};
    case Ev::Delved: return {0.1f, 0, 0.4f};      case Ev::Vanished: return {0, 0.7f, 0.8f};
    case Ev::Perished: return {0, 1.0f, 0.9f};    case Ev::Rescued: return {0.95f, -0.9f, 0.9f};
    case Ev::Returned: return {0.7f, -0.9f, 0.6f};
    case Ev::Wonder: return {0, 0, 0.75f};        case Ev::Blessed: return {0.15f, 0, 0.2f};
    case Ev::Cursed: return {-0.9f, 0.9f, 0.8f};  case Ev::Accused: return {-0.15f, 0.7f, 0.85f};
    case Ev::Cleared: return {0, -0.6f, 0.7f};    case Ev::Banished: return {0, 0.95f, 0.9f};
    case Ev::CameBack: return {0, 0, 0.65f};      case Ev::Haunted: return {0, 0.4f, 0.7f};
    case Ev::Laid: return {0.6f, 0, 0.7f};
    case Ev::Settled: return {0.05f, 0, 0.3f};     case Ev::Evicted: return {0, 0, 0.35f};
    case Ev::Jilted: return {-0.5f, 0.95f, 0.85f}; case Ev::Adopted: return {0.45f, -0.6f, 0.6f};
    case Ev::Spoke: return {0, 0, 0.3f};           case Ev::Levied: return {0, 0.2f, 0.35f};
    case Ev::BoughtUp: return {0, 0.1f, 0.25f};    case Ev::Enlisted: return {0, 0, 0.55f};
    case Ev::FellInWar: return {0, 1.0f, 0.9f};    case Ev::HomeFromWar: return {0.3f, -0.9f, 0.7f};
    case Ev::WarBegan: return {0, 0.6f, 0.95f};    case Ev::Crowned: return {0, 0, 0.8f};
    case Ev::Tried: return {-0.25f, 0, 0.55f};    case Ev::Acquitted: return {0, -0.5f, 0.6f};
    case Ev::Hanged: return {0, 1.0f, 1.0f};      case Ev::Outlawed: return {0, 0.9f, 0.85f};
    case Ev::Named: return {0.1f, -0.2f, 0.2f}; case Ev::SwornKin: return {0.1f, -0.4f, 0.4f}; case Ev::RingCracked: return {0, 0.2f, 0.35f}; case Ev::Won: return {0.1f, 0, 0.25f}; case Ev::Cheated: return {-0.5f, 0.35f, 0.4f};
    case Ev::Attempted: return {-0.9f, 0.9f, 0.9f};
    case Ev::Waited: return {0, 0.5f, 0.35f}; case Ev::TakenIn: return {0.4f, 0, 0.3f}; case Ev::Tamed: return {0.15f, 0, 0.55f}; case Ev::Bitten: return {0, 0.3f, 0.3f}; case Ev::Beaten: return {-0.35f, 0, 0.3f};
    case Ev::HostCame: return {0, 0.3f, 0.7f}; case Ev::GatesShut: return {0, 0, 0.8f}; case Ev::GateOpened: return {-0.7f, 0, 0.9f}; case Ev::TownTaken: return {0, 0.3f, 0.85f}; case Ev::SiegeLifted: return {0, -0.7f, 0.9f}; case Ev::Battled: return {0, 0.4f, 0.9f}; case Ev::Defended: return {0, -0.5f, 0.9f};
    case Ev::CutDown: return {0, 1.0f, 0.95f}; case Ev::Quartered: return {0, 0.2f, 0.3f}; case Ev::StoodFast: return {0.35f, 0, 0.5f}; case Ev::CarriedOut: return {0.5f, 0, 0.6f}; case Ev::Championed: return {0.4f, 0, 0.9f}; case Ev::Smuggled: return {0.5f, 0, 0.6f}; case Ev::Buried: return {0.35f, 0, 0.4f}; case Ev::PeaceMade: return {0.7f, 0, 0.95f};
    case Ev::Righted: return {0, -0.9f, 0.8f};
    case Ev::LampCarried: return {0.05f, 0.35f, 0.2f};
    case Ev::GotUp: return {0, 0.1f, 0.95f};
    case Ev::PassedOn: return {0.1f, -0.2f, 0.6f};
    case Ev::Crafted: return {0.2f, 0, 0.4f};      case Ev::Made: return {0.4f, -0.5f, 0.25f};
    case Ev::Raised: return {0.25f, 0, 0.5f};
    case Ev::Founded: return {0.3f, 0, 0.8f};
    case Ev::Grew: return {0.2f, 0, 0.7f};
    case Ev::Poisoned: return {-0.9f, 0.95f, 0.85f};
    default: return {0, 0, 0.2f};
  }
}

// How news lands: what it does to this person's heart and to their opinion of those involved.
void Town::feel(Person& p, const Event& e, Id blamed, float strength, bool firsthand, float& feeling) {
  const Impact im = impactOf(e.kind);
  auto aff = [&](Id who) -> float { if (who < 0 || who == p.id) return 0; const Rel* r = findRel(p.id, who); return r ? r->affection / 100 : 0; };
  float victim = aff(e.b);
  feeling = 0;
  if (e.a == p.id || blamed == p.id) {  // their own doing or fortune
    switch (e.kind) {
      case Ev::Wedding: feeling = 1.0f; break;   case Ev::Betrothal: feeling = 0.7f; break; case Ev::Courting: feeling = 0.5f; break;
      case Ev::Birth: feeling = 0; break;        case Ev::Breakup: feeling = -0.35f; break; case Ev::Quarrel: feeling = -0.2f; break;
      case Ev::Fight: feeling = -0.3f; break;    case Ev::Theft: feeling = -0.3f * (p.trait[Honesty] + 0.6f); break;
      case Ev::Named: feeling = 0.5f; break; case Ev::SwornKin: feeling = 0.9f; break; case Ev::RingCracked: feeling = -0.6f; break; case Ev::Won: case Ev::TakenIn: case Ev::Tamed: feeling = 0.6f; break;
      case Ev::Arrest: case Ev::Tried: feeling = -0.8f; break;   case Ev::Hired: feeling = 0.4f; break;     case Ev::LaidOff: feeling = -0.6f; break;
      case Ev::Opened: feeling = 0.8f; break;    case Ev::Closed: feeling = -0.8f; break;   case Ev::Mastery: feeling = 0.8f; break;
      case Ev::Delved: feeling = 0.3f; break; case Ev::Rescued: feeling = 0.8f; break; case Ev::Returned: feeling = 0.5f; break;
      case Ev::Laid: feeling = 0.5f; break; case Ev::CameBack: feeling = 0.8f; break; case Ev::Accused: feeling = 0.1f; break;
      case Ev::Slain: feeling = 0.8f; break; case Ev::Faced: feeling = 0.2f; break; case Ev::Fled: feeling = -0.4f; break;
      case Ev::Elected: feeling = 0.9f; break;   case Ev::DreamCameTrue: feeling = 0.9f; break; case Ev::Gift: case Ev::Helped: case Ev::Made: feeling = 0.2f; break;
      case Ev::FellIll: feeling = -0.2f; break;  case Ev::Recovered: feeling = 0.3f; break; case Ev::Reconciled: feeling = 0.3f; break; case Ev::CameOfAge: feeling = 0.3f; break;
      case Ev::Rescue: feeling = 0.6f; break;    case Ev::Freed: feeling = 0.4f; break; case Ev::Inherited: feeling = 0.1f; break;
      default: break;
    }
    return;
  }
  if (e.b == p.id && e.kind == Ev::Birth) feeling = 1;
  else if (e.b == p.id) feeling = -im.harm * (e.kind == Ev::Wedding ? 3.3f : e.kind == Ev::Betrothal ? 3.5f : 1.0f);
  else if (e.kind == Ev::Death) { float t = aff(e.a); feeling = t > 0 ? -t * (related(p, P(e.a)) || p.partner == e.a ? 1.3f : 0.9f) : 0.05f; }
  else if (e.kind == Ev::Birth) feeling = e.a >= 0 && P(e.a).father == p.id ? 1.0f : 0.1f + 0.7f * std::max(aff(e.b), 0.0f);
  else if (e.kind == Ev::SpireLit) feeling = 0.4f;
  else if (e.kind == Ev::SpireDark || e.kind == Ev::HarvestFailed || e.kind == Ev::Fever) feeling = -0.35f - 0.2f * p.trait[Worry];
  else if (e.kind == Ev::Mauled) feeling = -0.2f - std::max(victim, 0.0f) * 0.7f - 0.15f * p.trait[Worry];
  else if (e.kind == Ev::Vanished || e.kind == Ev::Perished || e.kind == Ev::FellInWar) feeling = -0.2f - std::max(victim, 0.0f) * 0.75f;
  else if (e.kind == Ev::Rescued) feeling = 0.25f + std::max(victim, 0.0f) * 0.7f;
  else if (e.kind == Ev::Slain) feeling = 0.35f;
  else if (e.kind == Ev::Haunted) feeling = -0.3f - 0.25f * p.trait[Worry];
  else if (e.kind == Ev::Festival || e.kind == Ev::HarvestGood) feeling = 0.3f;
  else if (im.harm > 0) feeling = -victim * im.harm;
  else feeling = 0.5f * aff(e.a) * (im.moral >= 0 ? 1.0f : -1.0f);
  if (e.kind == Ev::Wonder) {  // the same wonder makes one neighbour kneel and another bar the door
    const float f = feelsMagic(p) / 100; const bool harm = e.amount >= 16, mine = e.b == p.id; feeling = harm ? (mine ? -0.9f : -0.4f) : mine ? 0.75f : f * 0.45f;
    if (blamed >= 0 && blamed != p.id) { Rel& r = rel(p.id, blamed); const float k = strength * (firsthand ? 1.0f : 0.5f), v = harm ? -0.8f : mine ? 0.8f : f; r.respect = clampf(r.respect + v * 16 * k, -100, 100); r.trust = clampf(r.trust + v * 14 * k, -100, 100); r.affection = clampf(r.affection + v * 9 * k, -100, 100); r.fear = clampf(r.fear + (harm ? 30.0f : std::max(0.0f, -v) * 28) * k * (1 - 0.5f * p.trait[Courage]), 0, 100); }
  }
  feeling = clampf(feeling, -1, 1);
  // Judgement of whoever they believe did it.
  if (blamed >= 0 && blamed != p.id && im.moral != 0) {
    Rel& r = rel(p.id, blamed);
    float care = e.b == p.id ? 1.6f : 0.35f + std::max(victim, -0.5f);
    float j = im.moral * strength * (firsthand || e.b == p.id ? 1.0f : 0.35f);  // hearsay moves people less than seeing it
    if (im.moral < 0) {  // friends make excuses; the honest do not
      float excuse = clampf(1 - r.affection / 160, 0.4f, 1.5f), strict = 1 + 0.4f * p.trait[Honesty];
      r.trust = clampf(r.trust + j * 34 * excuse * strict, -100, 100); r.respect = clampf(r.respect + j * 26 * excuse, -100, 100);
      r.affection = clampf(r.affection + j * 30 * care * excuse, -100, 100);
      if (e.kind == Ev::Fight || e.kind == Ev::Threat) r.fear = clampf(r.fear + strength * (e.b == p.id ? 30.0f : 10.0f) * (1 - p.trait[Courage]), 0, 100);
    } else {
      r.respect = clampf(r.respect + j * 22, -100, 100); r.trust = clampf(r.trust + j * 14, -100, 100);
      r.affection = clampf(r.affection + j * 24 * std::max(care, 0.2f), -100, 100);
    }
  }
}

void Town::learn(Person& p, int32_t event, Id blamed, Id from, int retellings, float strength) {
  if (!p.alive || !p.inTown) return;
  for (Memory& k : p.memories) {
    if (k.event != event) continue;
    if (k.blamed < 0 && blamed >= 0) {  // now they know, or think they know, who did it
      k.blamed = blamed; k.from = from; const Event ev = *findEvent(event); float f; feel(p, ev, blamed, strength * 0.8f, from < 0, f);
    }
    return;
  }
  const Event* e = findEvent(event);
  if (!e) return;
  const Event ev = *e;
  Memory k; k.event = event; k.blamed = blamed; k.from = from; k.day = today(); k.strength = ev.kind == Ev::Quarrel ? strength * 0.6f : strength;
  k.firsthand = from < 0; k.retellings = static_cast<uint8_t>(retellings);
  feel(p, ev, blamed, strength, k.firsthand, k.feeling);
  if (p.memories.size() >= 36) {
    size_t w = 0; float low = 1e9f;
    for (size_t i = 0; i < p.memories.size(); ++i) { const Memory& o = p.memories[i]; float v = o.strength * (0.3f + std::fabs(o.feeling)); if (v < low) { low = v; w = i; } }
    p.memories.erase(p.memories.begin() + static_cast<std::ptrdiff_t>(w));
  }
  p.memories.push_back(k);
  // A power's name is made or ruined one listener at a time.
  if (ev.power >= 0 && static_cast<size_t>(ev.power) < view_.size() && !p.player) { float& v = view_[static_cast<size_t>(ev.power)]; v = clampf(v + impactOf(ev.kind).moral * k.strength * (k.firsthand ? 1.0f : 0.6f) * 130 / static_cast<float>(people_.size() + 200), -100, 100); }
}

void Town::noteLife(Id person, int32_t event) { if (person >= 0) P(person).life.push_back({event}); }

// Talk to whoever is around.
void Town::mingle(Person& p, int minutes) {
  float tries = static_cast<float>(minutes) / 45.0f * (1.0f + 0.5f * p.trait[Sociability]);
  int n = static_cast<int>(tries) + (rng_.chance(tries - std::floor(tries)) ? 1 : 0);
  for (int k = 0; k < std::min(n, 4); ++k) {
    const std::vector<Id>& occ = L(p.act.place).occupants;
    Id pick = None; float bestW = 0;
    for (int t = 0; t < 5 && !occ.empty(); ++t) {
      Id q = occ[static_cast<size_t>(rng_.below(static_cast<int>(occ.size())))];
      if (q == p.id || !awakeHere(P(q), p.act.place) || ageOn(P(q), today()) < 3) continue;
      const Rel* r = findRel(p.id, q);
      float w = 10 + rng_.range(0, 20) + (r ? r->affection * 0.35f + r->familiarity * 0.1f : p.trait[Sociability] * 8);
      if (w > bestW) { bestW = w; pick = q; }
    }
    if (pick >= 0 && !P(pick).player) converse(p, P(pick));
  }
}

void Town::converse(Person& a, Person& b) {
  const int day = today();
  Rel& ra = rel(a.id, b.id); Rel& rb = rel(b.id, a.id);
  const float c = compat(a, b);
  float tone = 0.16f + c * 0.42f + (a.mood + b.mood) / 700 + (ra.affection + rb.affection) / 520 + (a.trait[Kindness] + b.trait[Kindness]) * 0.12f + rng_.bell() * 0.26f;
  if (a.act.kind == Act::Drink && rng_.chance(0.12f)) tone -= 0.3f;
  for (Rel* r : {&ra, &rb}) { r->familiarity = clampf(r->familiarity + 2.2f, 0, 100); r->lastMetDay = day; }
  a.social = clampf(a.social + 13, 0, 100); b.social = clampf(b.social + 11, 0, 100);
  const bool child = ageOn(a, day) < 14 || ageOn(b, day) < 14;
  int about = 0;  // the crown, the Union and the Concord come up at every table now
  if (strife_ && !child && rng_.chance(strife_->heat * 0.0011f)) {
    const int gap[3] = {a.crown * b.crown < 0 ? std::min(std::abs(int(a.crown)), std::abs(int(b.crown))) : 0, a.elven * b.elven < 0 ? std::min(std::abs(int(a.elven)), std::abs(int(b.elven))) : 0, a.concord * b.concord < 0 ? std::min(std::abs(int(a.concord)), std::abs(int(b.concord))) : 0};
    const int k = gap[0] >= gap[1] && gap[0] >= gap[2] ? 0 : gap[1] >= gap[2] ? 1 : 2; if (gap[k] > 24) { tone -= 0.25f + static_cast<float>(gap[k]) * 0.009f; about = k + 1; } else if (a.crown * b.crown > 600) tone += 0.08f;
  }
  if (tone < -0.28f) {
    float hurt = (-tone) * 7;
    ra.affection = clampf(ra.affection - hurt, -100, 100); rb.affection = clampf(rb.affection - hurt * 1.1f, -100, 100);
    ra.trust = clampf(ra.trust - hurt * 0.5f, -100, 100); rb.trust = clampf(rb.trust - hurt * 0.5f, -100, 100);
    float temper = -a.trait[Kindness] + a.trait[Courage] * 0.5f + (a.act.kind == Act::Drink ? 0.4f : 0.0f);
    if (!child && ra.affection < -35 && tone < -0.5f && temper > 0.4f && rng_.chance(0.018f)) { brawl(a, b); return; }
    if (tone < -0.42f && rng_.chance(about ? 0.3f : 0.09f)) { int32_t e = happen(Ev::Quarrel, a.id, b.id, a.act.place, static_cast<float>(about), 0); if (rng_.chance(0.5f)) witness(e, a.act.place); }
    if (a.partner == b.id && a.bond != Bond::Married && ra.affection < 15) endBond(a, false);
    return;
  }
  const float warm = 0.5f + std::max(0.0f, tone) * 1.5f;
  bool wereFoes = ra.affection < -30 && rb.affection < -10;
  // Familiarity settles two people at the level their characters allow; it does not make everyone best friends.
  const bool kin = a.household == b.household || related(a, b) || a.partner == b.id;
  const float level = kin ? 52 + c * 40 : 2 + c * 80;
  for (Rel* r : {&ra, &rb}) {
    float gap = level - r->affection;
    r->affection = clampf(r->affection + (gap > 0 ? std::min(warm, gap * 0.08f) : gap * 0.012f), -100, 100);
  }
  for (Rel* r : {&ra, &rb}) r->trust = clampf(r->trust + clampf((r->affection * 0.8f + 12 - r->trust) * 0.04f, -0.6f, 1.2f), -100, 100);
  if (wereFoes && tone > 0.35f && rng_.chance(0.3f)) { ra.affection += 28; rb.affection += 28; happen(Ev::Reconciled, a.id, b.id, a.act.place, 0, 1); }
  gossip(a, b); gossip(b, a);  // may add acquaintances, so look the pair up again
  // A friend in need.
  const float fond = rel(a.id, b.id).affection, owed = rel(a.id, b.id).debt;
  if (!child && a.household != b.household && !a.visitor && !b.visitor && fond > 45 && a.trait[Kindness] > -0.2f) {
    Household &ha = houseOf(a), &hb = houseOf(b);
    if (hb.coin < 15 && ha.coin > 150 && rel(b.id, a.id).debt < 50 && rng_.chance(0.4f)) {
      float loan = 25; ha.coin -= loan; hb.coin += loan; rel(b.id, a.id).debt += loan; happen(Ev::Gift, a.id, b.id, a.act.place, loan, 0);
    } else if (owed > 0 && ha.coin > owed * 5) {
      ha.coin -= owed; hb.coin += owed; happen(Ev::Repaid, a.id, b.id, a.act.place, owed, 0); rel(a.id, b.id).debt = 0;
    }
  }
  if (!child && a.partner < 0 && b.partner < 0 && !b.player && attractedTo(a, b) && attractedTo(b, a)) {
    Rel& x = rel(a.id, b.id); Rel& y = rel(b.id, a.id);
    x.attraction = clampf(x.attraction + std::max(0.0f, 1.6f + 5 * c + tone * 3), 0, 100); y.attraction = clampf(y.attraction + std::max(0.0f, 1.6f + 5 * c + tone * 3), 0, 100);
    if (x.attraction > 32 && y.attraction > 28 && x.affection > 22 && y.affection > 18 && rng_.chance(0.35f + 0.2f * a.trait[Courage])) startCourting(a, b);
  }
}

int Town::newsFor(const Person& p) const {
  int best = -1; float bv = 0.10f;
  for (size_t i = 0; i < p.memories.size(); ++i) {
    const Memory& k = p.memories[i]; const Event* e = findEvent(k.event);
    if (!e || k.toldPlayer || e->a == player_ || e->b == player_ || (e->a == p.id && impactOf(e->kind).moral < -0.1f)) continue;
    float v = impactOf(e->kind).gravity * k.strength * (e->a == p.id || e->b == p.id ? 0.5f : 1.0f) * (e->origin >= 0 ? 1.25f : 1.0f) * (e->weight >= 2 ? 1.3f : 1.0f) - static_cast<float>(today() - k.day) * 0.004f;
    if (v > bv) { bv = v; best = static_cast<int>(i); }
  }
  return best;
}

// Pass on the most interesting thing the listener has not heard.
void Town::gossip(Person& a, Person& b) {
  if (!rng_.chance(0.24f + 0.14f * a.trait[Sociability]) || ageOn(a, today()) < 8) return;
  int bestI = -1; float bestV = 0.20f;
  for (size_t i = 0; i < a.memories.size(); ++i) {
    const Memory& k = a.memories[i]; const Event* e = findEvent(k.event);
    if (!e || k.strength < 0.12f || e->b == b.id || e->a == b.id || k.blamed == b.id) continue;
    if (e->a == a.id && impactOf(e->kind).moral < -0.1f) continue;  // people do not confess in passing
    float v = impactOf(e->kind).gravity * k.strength * (e->weight >= 2 ? 1.3f : 1.0f) * (player_ >= 0 && e->origin < 0 && (e->a == player_ || e->b == player_) ? 1.35f : 1.0f);  // a newcomer is always news, where they are
    if (v <= bestV) continue;
    bool known = false;
    for (const Memory& o : b.memories) if (o.event == k.event && (o.blamed >= 0 || k.blamed < 0)) { known = true; break; }
    if (!known && k.blamed >= 0 && !k.firsthand) {  // an accusation only sticks to someone the listener could believe it of
      for (const Memory& o : b.memories) if (o.event == k.event) { const Rel* r = findRel(b.id, k.blamed); known = !r || r->trust > -12; break; }
    }
    if (!known) { bestV = v; bestI = static_cast<int>(i); }
  }
  if (bestI < 0) return;
  const Memory k = a.memories[static_cast<size_t>(bestI)]; const Event ev = *findEvent(k.event);
  Id blamed = k.blamed; float faith = 0.62f + rel(b.id, a.id).trust / 260;
  const bool deed = impactOf(ev.kind).moral < -0.2f;
  if (deed && blamed < 0 && ev.tale.empty() && rng_.chance(0.006f - 0.005f * a.trait[Honesty])) {  // someone unknown did it, and people like to guess
    float worst = -25; for (const Rel& r : a.rels) if (r.affection < worst && r.trust < 0 && P(r.other).alive && r.other != b.id && r.other != ev.b && ageOn(P(r.other), today()) >= 14) { worst = r.affection; blamed = r.other; }
    if (blamed >= 0) for (Memory& mine : a.memories) if (mine.event == k.event) { mine.blamed = blamed; mine.from = a.id; }
  }
  learn(b, k.event, blamed, a.id, k.retellings + 1, clampf(k.strength * faith, 0.1f, 0.9f));
}

void Town::startCourting(Person& a, Person& b) {
  a.partner = b.id; b.partner = a.id; a.bond = b.bond = Bond::Courting; a.bondDay = b.bondDay = today();
  int32_t e = happen(Ev::Courting, a.id, b.id, a.act.place, 0, 1); noteLife(a.id, e); noteLife(b.id, e);
}

void Town::endBond(Person& a, bool died) {
  if (a.partner < 0) return;
  Person& b = P(a.partner);
  bool married = a.bond == Bond::Married;
  a.partner = b.partner = None; a.bond = b.bond = Bond::None; a.bondDay = b.bondDay = today();
  gatherings_.erase(std::remove_if(gatherings_.begin(), gatherings_.end(), [&](const Gathering& g) { return g.kind == GatherKind::Wedding && (g.a == a.id || g.b == a.id); }), gatherings_.end());
  if (died) return;
  int32_t e = happen(Ev::Breakup, a.id, b.id, a.act.place, 0, married ? 2 : 1); noteLife(a.id, e); noteLife(b.id, e);
  rel(a.id, b.id).attraction *= 0.3f; rel(b.id, a.id).attraction *= 0.5f;
  if (married && a.household == b.household) moveOut(a);
}

void Town::brawl(Person& a, Person& b) {
  int32_t e = happen(Ev::Fight, a.id, b.id, a.act.place, 0, 2); witness(e, a.act.place);
  noteLife(a.id, e); noteLife(b.id, e);
  float pa = 0.5f + 0.25f * (a.trait[Courage] - b.trait[Courage]) + (static_cast<float>(a.build) - static_cast<float>(b.build)) * 0.06f;
  Person& loser = rng_.chance(pa) ? b : a;
  loser.injury = clampf(loser.injury + rng_.range(0.15f, 0.6f), 0, 1); loser.health = clampf(loser.health - rng_.range(3, 14), 1, 100);
  interrupt(a, 2); interrupt(b, 2);
}

}  // namespace hz
