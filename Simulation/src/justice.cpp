// Clues, the watch, the accused, and a room full of people who have already made up their minds.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
constexpr int kTrialHour = 10, kTrialEnds = 18, kLooking = 30;
int kindOf(const Case& c) { return c.kind == Ev::Murdered ? 3 : c.kind == Ev::Fire || c.kind == Ev::Attempted ? 2 : c.kind == Ev::Theft ? 1 : 0; }
std::string nth(const std::vector<std::string>& v, uint64_t s) { return v[static_cast<size_t>(s % v.size())]; }
bool barefaced(Folk f) { return f == Folk::Lizardfolk || f == Folk::Goblin; }
}  // namespace

uint8_t habitOf(const Person& p) { return static_cast<uint8_t>(mix64((static_cast<uint64_t>(p.soul) + 2) * 0x9e37ULL + 41u) % kHabits); }
const char* habitText(int habit) {
  static const char* const t[kHabits] = {"smells of pipe smoke", "chews cloves", "is left-handed", "wears nailed boots", "carries a blue thread for luck", "cracks nuts all day", "smells of lavender soap", "drags one foot a little"};
  return t[clampi(habit, 0, kHabits - 1)];
}
uint8_t treadOf(const Person& p) { if (p.folk == Folk::Lizardfolk || p.folk == Folk::Beastfolk) return 3; const float s = folkInfo(p.folk).height * (0.94f + 0.04f * static_cast<float>(p.build)); return s < 0.86f ? 0 : s > 1.05f ? 2 : 1; }
uint8_t hairOf(const Person& p, int age) { return barefaced(p.folk) ? 7 : age > 62 ? 6 : static_cast<uint8_t>(p.hair % 6); }
const char* hairText(int hair) { static const char* const t[] = {"dark brown", "brown", "light brown", "fair", "red", "black", "grey", "no"}; return t[clampi(hair, 0, 7)]; }
bool fits(const Clue& c, const Person& p, int age) { return c.kind == ClueKind::Hair ? hairOf(p, age) == c.value : c.kind == ClueKind::Tread ? treadOf(p) == c.value : c.kind == ClueKind::Habit ? habitOf(p) == c.value : true; }
const char* sentenceName(Sentence s) { static const char* const t[] = {"nothing", "a fine", "paying for the damage", "a day in the stocks", "working it off", "prison", "a blood-price", "exile", "the noose"}; return t[clampi(static_cast<int>(s), 0, 8)]; }

struct Court {
  Region& r; Justice& w; Rng rng{1};
  explicit Court(Region& region) : r(region), w(*region.justice_) { rng.s = w.dice; }
  ~Court() { w.dice = rng.s; }
  Court(const Court&) = delete;
  Court& operator=(const Court&) = delete;
  Town& T(int i) { return *r.towns_[ix(i)]; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  static Id hall(const Town& c) { return c.meetingPlace(PlaceKind::Hall); }
  int32_t event(Town& c, Ev k, Id a, Id b, Id where, float amount, int weight) { const int32_t e = c.happen(k, a, b, where, amount, weight); c.witness(e, where); return e; }
  static int trade(const Town& c, const Person& p) { return p.business >= 0 ? static_cast<int>(c.B(p.business).kind) : -1; }
  static bool suits(const Town& c, const Clue& k, const Person& p) { return k.kind == ClueKind::Trade ? trade(c, p) == k.value : fits(k, p, c.age(p)); }
  static bool about(const Town& c, const Person& p) { return p.alive && (p.player ? c.player_ == p.id : p.inTown && !p.visitor && !p.away && p.household >= 0); }

  // ---- what the room thinks
  static float standing(const Town& c, Id who) {  // -1 .. 1
    float s = 0; int n = 0; for (const Person& q : c.people_) if (q.id != who && q.alive && q.inTown) if (const Rel* k = c.findRel(q.id, who)) { if (k->familiarity < 4 && k->affection == 0) continue; s += k->affection * 0.5f + k->trust * 0.3f + k->respect * 0.3f; ++n; }
    return n ? clampf(s / (static_cast<float>(n) + 6) / 34, -1, 1) : 0;
  }
  static float credence(const Town& c, Id who) { return clampf(0.6f + 0.4f * standing(c, who), 0.25f, 1); }

  // Who was with somebody while it happened, out of what people did that day.
  static Id whereAt(const Person& p, Minute t) { if (p.diary.empty() || p.diary.front().t > t) return None; Id at = None; for (const DiaryEntry& d : p.diary) { if (d.t > t) break; at = d.act.kind == Act::Sleep ? None : d.act.place; } return at; }
  static Id company(const Town& c, const Case& k, Id who) {
    const Person& p = c.P(who); const Id at = whereAt(p, k.when); if (at < 0 || at == k.place || who == k.culprit) return None;
    Id best = None; float top = -1; for (const Person& q : c.people_) if (q.id != who && q.alive && !q.player && c.age(q) >= 10 && whereAt(q, k.when) == at) { const Rel* l = c.findRel(q.id, who); const float s = l ? l->familiarity + 1 : 0.5f; if (s > top) { top = s; best = q.id; } } return best;
  }

  // ---- a crime comes to light
  Case* open(int t, const Event& e, Id by) {
    for (Case& c : w.list) if (c.town == t && c.event == e.id) return &c;
    Town& c = T(t); Case k; k.id = w.next++; k.event = e.id; k.town = static_cast<int16_t>(t); k.kind = e.kind; k.culprit = by; k.victim = e.b; k.place = e.place; k.when = e.t; k.opened = today();
    if (by >= 0) {
      const Person& p = c.P(by); const int age = c.age(p); std::vector<Clue> all; if (hairOf(p, age) < 7) all.push_back({ClueKind::Hair, hairOf(p, age)}); all.push_back({ClueKind::Tread, treadOf(p)}); all.push_back({ClueKind::Habit, habitOf(p)}); if (trade(c, p) >= 0) all.push_back({ClueKind::Trade, static_cast<uint8_t>(trade(c, p))});
      const size_t keep = static_cast<size_t>(3 + rng.below(2)); while (all.size() > keep) all.erase(all.begin() + rng.below(static_cast<int>(all.size()))); for (size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[ix(rng.below(static_cast<int>(i)))]); k.clues = all;
    }
    w.list.push_back(k); return &w.list.back();
  }
  void charge(Case& k, Id who, bool arrested) {
    Town& c = T(k.town); k.stage = CaseStage::Charged; k.suspect = who; k.trial = today() + 2; k.word = 0; k.spoken = false; k.verdict = Verdict::None; k.sentence = Sentence::None; k.account.clear();
    Person& p = c.P(who); if (!arrested) { const int32_t e = c.happen(Ev::Arrest, who, None, c.findPlace(PlaceKind::Watch, None), 0, 2); c.noteLife(who, e); c.witness(e, p.act.place); }
    for (Event& e : c.events_) if (e.id == k.event) e.closed = true;
    if (!p.player) {
      p.jailUntilDay = k.trial + 1; c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); const Minute day = k.trial * static_cast<Minute>(kDay); Gathering g{GatherKind::Trial, hall(c), day + hm(9, 45), day + hm(11), who, k.victim, false}; g.ref = k.id; c.gatherings_.push_back(g);
    }
  }

  void look(int t) {
    Town& c = T(t); int32_t& last = w.seen[ix(t)]; size_t i = c.events_.size(); while (i > 0 && c.events_[i - 1].id > last) --i;
    for (const size_t end = c.events_.size(); i < end; ++i) {
      const Event e = c.events_[i]; last = e.id; if (e.origin >= 0) continue;
      if (e.kind == Ev::Theft && e.a >= 0) open(t, e, e.a);
      else if (e.kind == Ev::Fire && e.a >= 0) open(t, e, e.a);
      else if ((e.kind == Ev::Murdered || e.kind == Ev::Attempted) && e.b >= 0) { const Id by = e.a >= 0 ? e.a : static_cast<Id>(e.amount) - 1; if (by < static_cast<Id>(c.people_.size())) open(t, e, by >= 0 ? by : None); }
      else if (e.kind == Ev::Arrest && e.a >= 0 && e.amount > 0) {
        const Event* was = c.findEvent(static_cast<int32_t>(e.amount)); if (!was) continue; const Event f = *was; if (f.kind != Ev::Theft && f.kind != Ev::Fire && f.kind != Ev::Fight && f.kind != Ev::Threat && f.kind != Ev::Murdered && f.kind != Ev::Attempted && f.kind != Ev::Extorted) continue;
        Case* k = open(t, f, f.a >= 0 ? f.a : f.kind == Ev::Murdered || f.kind == Ev::Attempted ? static_cast<Id>(f.amount) - 1 : None); if (k && k->stage == CaseStage::Open) charge(*k, e.a, true);
      }
    }
  }

  // ---- the watch: patient, short of hands, and only human
  void patrol(Case& k) {
    Town& c = T(k.town); if (k.stage != CaseStage::Open) return;
    if (today() - k.opened > kLooking) { k.stage = CaseStage::Closed; k.verdict = Verdict::Cold; k.closed = today(); return; }
    if (k.culprit >= 0 && k.culprit != c.player_ && !c.P(k.culprit).alive) { k.stage = CaseStage::Closed; k.verdict = Verdict::Cold; k.closed = today(); return; }
    const float keen = kindOf(k) > 1 && k.kind != Ev::Fire ? 0.5f : 0.2f; if (!rng.chance(keen)) return;
    int known = 0; for (Clue& q : k.clues) { if (q.watch) ++known; else if (rng.chance(0.5f)) { q.watch = true; ++known; break; } }
    if (known < std::min<int>(3, static_cast<int>(k.clues.size())) || today() - k.opened < 3 || !rng.chance(0.4f)) return;
    Id best = None; float top = 0.5f; for (const Person& p : c.people_) {
      if (!about(c, p) || c.age(p) < 15 || p.jailUntilDay > c.today()) continue;
      float s = 0; for (const Clue& q : k.clues) if (q.watch) s += suits(c, q, p) ? 0.25f : -0.5f; if (s <= 0) continue;
      s -= standing(c, p.id) * 0.3f; if (company(c, k, p.id) >= 0) s -= 0.35f; if (p.id == k.culprit && known > 2) s += 0.12f; if (s > top) { top = s; best = p.id; }
    }
    if (best < 0) return;
    if (r.powers_->pocket[ix(k.town)] >= 0 && c.P(best).faction == r.powers_->pocket[ix(k.town)]) return;  // told to look elsewhere
    charge(k, best, false);
  }

  // ---- the day itself
  float weight(const Case& k, std::string& told) const {
    const Town& c = r.town(k.town); const Person& p = c.P(k.suspect); float g = 0.14f; int match = 0, miss = 0; for (const Clue& q : k.clues) if (q.watch || (q.found && k.accuser)) (suits(c, q, p) ? match : miss)++;
    g += 0.14f * static_cast<float>(match) - 0.2f * static_cast<float>(miss);
    float seen = 0; int eyes = 0; Id first = None; for (const Person& q : c.people_) { if (!q.alive || q.player || q.id == k.suspect || !(q.inTown || q.away)) continue; for (const Memory& m : q.memories) if (m.event == k.event && m.blamed == k.suspect && m.firsthand) { const float s = 0.4f * credence(c, q.id); seen += s * std::max(0.25f, 1 - 0.3f * static_cast<float>(eyes)); if (!eyes++) first = q.id; break; } }
    for (const Statement& s : k.said) if (s.saw && s.named == k.suspect && k.accuser && s.who != first) { seen += 0.22f * credence(c, s.who); if (!eyes++) first = s.who; }
    g += std::min(seen, 0.85f); const Id with = company(c, k, k.suspect); if (with >= 0) g -= 0.3f * credence(c, with);
    const float like = standing(c, k.suspect); g -= like * 0.34f; if (p.household >= 0 && c.houseOf(p).coin > 500) g -= 0.07f; const int own = r.powers_->pocket[ix(k.town)]; if (own >= 0 && p.faction == own) g -= 0.25f;
    told += eyes > 1 ? c.fullName(first) + " said what they saw, and " + (eyes == 2 ? "one other" : std::to_string(eyes - 1) + " others") + " said the same. " : eyes ? c.fullName(first) + " said what they saw. " : nth({"Nobody had seen it. ", "There was nobody who saw it done. ", "They asked three times if anyone had seen it, and nobody had. "}, mix64(static_cast<uint64_t>(k.id)));
    if (match) told += match > 1 ? nth({"The guard laid out what was found, piece by piece, and it fitted. ", "Everything that was found on the floor matched. ", "The guard read a list, and looked up at the accused after every line. "}, mix64(static_cast<uint64_t>(k.id) + 9)) : "The guard held up the one thing that was found. ";
    if (miss) told += "Somebody asked why part of it didn't fit, and nobody had an answer. ";
    if (with >= 0) told += c.fullName(with) + " swore they were together that whole time. ";
    const bool you = k.suspect == c.player_; told += like > 0.25f ? std::string(you ? "People spoke up for you without being asked. " : "People spoke up for them without being asked. ") : like < -0.2f ? nth({you ? "Nobody in the room was sorry to see you there. " : "Nobody in the room was sorry to see them there. ", you ? "You looked for a friend in the room, and there wasn't one. " : "They have few friends, and none of them came. ", "Somebody laughed, and was told not to. "}, mix64(static_cast<uint64_t>(k.id) + 5)) : std::string(); return g + k.word;
  }
  bool kin(const Town& c, Id a, Id b) const { const Person& p = c.P(a); return p.partner == b || p.mother == b || p.father == b || c.P(b).mother == a || c.P(b).father == a; }
  Id mourner(const Town& c, const Case& k) const { if (k.victim < 0) return None; for (const Person& q : c.people_) if (q.alive && !q.player && (q.inTown || q.away) && c.age(q) >= 18 && q.household >= 0 && kin(c, q.id, k.victim)) return q.id; return None; }
  static bool raising(const Town& c, const Person& p) { if (p.household < 0) return false; bool child = false; for (Id i : c.houseOf(p).members) { const Person& q = c.P(i); if (i == p.id || !(q.inTown || q.away)) continue; if (c.age(q) >= 18) return false; child = true; } return child; }
  int before(const Case& k) const { int n = 0; for (const Case& c : w.list) n += c.town == k.town && c.id != k.id && c.verdict == Verdict::Guilty && !c.wrong && c.suspect == k.suspect; return n; }

  Sentence choose(const Case& k, bool sorry) {
    const Town& c = r.town(k.town); const Person& p = c.P(k.suspect); const float purse = p.household >= 0 ? c.houseOf(p).coin : 0; const int old = before(k), what = kindOf(k); const Event* e = c.findEvent(k.event); const float sum = e && k.kind == Ev::Theft ? e->amount : 0;
    const float stern = c.mayor_ >= 0 ? -c.P(c.mayor_).trait[Kindness] : 0; if (c.age(p) < 18) return what == 3 ? Sentence::Prison : sorry ? Sentence::Fine : Sentence::Stocks;
    if (what == 3) { const Id m = mourner(c, k); if (m >= 0 && purse >= 150 && !old && c.P(m).trait[Kindness] + (sorry ? 0.5f : 0.0f) > 0.1f) return Sentence::BloodPrice; if (sorry || raising(c, p) || p.visitor) return p.player ? Sentence::Exile : Sentence::Prison; return rng.chance(0.45f + 0.35f * stern + 0.3f * static_cast<float>(old)) ? Sentence::Noose : Sentence::Exile; }
    if (what == 2) return purse > 120 && !old ? Sentence::Mend : old > 1 ? Sentence::Exile : Sentence::Prison;
    if (what == 1) return old > 2 ? Sentence::Exile : old || (sum > 60 && !sorry) ? Sentence::Prison : sum < 25 || c.age(p) > 64 ? Sentence::Stocks : purse > sum * 2 && sorry ? Sentence::Fine : Sentence::Labour;
    return old > 1 ? Sentence::Prison : sorry || purse > 60 ? Sentence::Fine : Sentence::Stocks;
  }
  float giveBack(Case& k, float share) {  // to whoever lost it
    Town& c = T(k.town); Person& p = c.P(k.suspect); const Event* e = c.findEvent(k.event); if (!e || p.household < 0 || (e->kind != Ev::Theft && e->kind != Ev::Extorted)) return 0; Household& h = c.houseOf(p); const float back = std::min(std::max(0.0f, h.coin) * share, e->amount); h.coin -= back;
    if (e->kind == Ev::Theft && e->place >= 0 && c.L(e->place).business >= 0) c.B(c.L(e->place).business).coin += back; else if (e->b >= 0 && c.P(e->b).household >= 0) c.houseOf(c.P(e->b)).coin += back; else c.treasury_ += back; return back;
  }
  float pay(Case& k, float sum, Id to) { Town& c = T(k.town); Household& h = c.houseOf(c.P(k.suspect)); const float s = std::min(std::max(0.0f, h.coin), sum); h.coin -= s; if (to >= 0) c.houseOf(c.P(to)).coin += s; else c.treasury_ += s; return s; }

  // The sentence is carried out. For the player, what takes time is left to whoever called.
  void carryOut(Case& k) {
    Town& c = T(k.town); Person& p = c.P(k.suspect); const Id at = hall(c), id = p.id; Sentence& s = k.sentence;
    if (s == Sentence::Noose && !p.player) { const int32_t e = event(c, Ev::Hanged, None, id, c.findPlace(PlaceKind::Square, None), 0, 3); c.noteLife(id, e); for (Id i : c.houseOf(p).members) if (i != id && c.P(i).inTown) c.learn(c.P(i), e, None, None, 0, 1); p.jailUntilDay = 0; c.die(p); return; }
    if (s == Sentence::Exile) { p.jailUntilDay = 0; const int32_t e = event(c, Ev::Outlawed, None, id, at, 0, 3); c.noteLife(id, e); if (r.castOut(k.town, id, 200 + 100 * kindOf(k))) return; s = Sentence::Prison; }  // there is nowhere to send them
    const int32_t e = event(c, Ev::Tried, id, None, at, static_cast<float>(s), 2); c.noteLife(id, e); giveBack(k, 1); p.jailUntilDay = 0;
    switch (s) {
      case Sentence::Fine: pay(k, 15 + 20 * static_cast<float>(before(k)), None); break;
      case Sentence::Mend: { const float cost = k.place >= 0 ? 40 + 160 * c.L(k.place).damage : 60; pay(k, cost, None); break; }
      case Sentence::Stocks: k.until = today() + 1; for (Person& q : c.people_) if (q.alive && q.inTown && q.id != id && rng.chance(0.2f)) if (Rel* l = c.findRel(q.id, id) ? &c.rel(q.id, id) : nullptr) l->respect = clampf(l->respect - 10, -100, 100); break;
      case Sentence::Labour: k.until = today() + 6 + rng.below(6); break;
      case Sentence::Prison: k.until = today() + (kindOf(k) == 3 ? 240 : kindOf(k) == 2 ? 40 : 10) + rng.below(8); break;
      case Sentence::BloodPrice: { const Id m = mourner(c, k); pay(k, 150, m); if (m >= 0) { Rel& l = c.rel(m, id); l.affection = clampf(l.affection + 15, -100, 100); } break; }
      default: break;
    }
    if (!p.player) { p.joy = clampf(p.joy - 20, 0, 100); if (s == Sentence::Stocks || s == Sentence::Labour || s == Sentence::Prison) p.jailUntilDay = k.until; c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); }
  }
  void walkFree(Case& k) { Town& c = T(k.town); Person& p = c.P(k.suspect); const int32_t e = event(c, Ev::Acquitted, None, p.id, hall(c), 0, 2); c.noteLife(p.id, e); p.jailUntilDay = 0; if (!p.player) { p.joy = clampf(p.joy + 15, 0, 100); c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); } }

  // Somebody else turns out to have done it, and whoever paid for it is told so.
  void putRight(const Case& k) {
    Town& c = T(k.town); for (Case& o : w.list) if (o.id != k.id && o.town == k.town && o.event == k.event && o.verdict == Verdict::Guilty && o.wrong) {
      o.wrong = false; o.verdict = Verdict::Innocent; ++w.righted; Person& p = c.P(o.suspect); const int32_t e = event(c, Ev::Righted, None, p.id, hall(c), 0, 3); c.noteLife(p.id, e); if (!p.alive) continue;
      if (o.until > today() && p.jailUntilDay == o.until) { p.jailUntilDay = 0; if (!p.player && p.inTown) c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); } o.until = 0; const float sum = std::min(60.0f, std::max(0.0f, c.treasury_)); c.treasury_ -= sum; if (p.household >= 0) c.houseOf(p).coin += sum;
      if (k.accuser && c.player_ >= 0 && p.id != c.player_) { Rel& l = c.rel(p.id, c.player_); l.affection = clampf(l.affection + 45, -100, 100); l.trust = clampf(l.trust + 45, -100, 100); l.respect = clampf(l.respect + 30, -100, 100); }
    }
  }

  void decideOn(Case& k, float g, bool sorry, const std::string& told) {
    Town& c = T(k.town); const float luck = rng.bell() * 0.1f; const bool guilty = sorry || g + luck > 0.5f; ++w.tried; k.stage = CaseStage::Closed; k.closed = today(); k.verdict = guilty ? Verdict::Guilty : Verdict::Innocent; k.wrong = guilty && k.suspect != k.culprit;
    const std::string n = k.suspect == c.player_ ? "you" : c.fullName(k.suspect); k.account = told;
    if (!guilty) { walkFree(k); k.account += k.suspect == c.player_ ? "It was not enough. You walked out by the front door." : "It was not enough, and " + n + " walked out by the front door."; if (k.suspect != k.culprit && k.culprit >= 0 && today() - k.opened < kLooking) { k.stage = CaseStage::Open; for (Clue& q : k.clues) q.watch = false; } return; }
    ++w.guilty; if (k.wrong) ++w.wronged; if (k.accuser && !k.wrong) ++w.solved; if (!k.wrong) putRight(k); k.sentence = choose(k, sorry); carryOut(k); k.account += (k.suspect == c.player_ ? "You were found guilty. The sentence was " : n + " was found guilty. The sentence was ") + std::string(sentenceName(k.sentence)) + ".";
    if (k.accuser && !k.wrong && c.player_ >= 0) for (Id q : {k.victim, mourner(c, k)}) if (q >= 0 && q != c.player_ && c.P(q).alive) { Rel& l = c.rel(q, c.player_); l.affection = clampf(l.affection + 22, -100, 100); l.trust = clampf(l.trust + 22, -100, 100); l.respect = clampf(l.respect + 20, -100, 100); }
  }
  void tryNow(Case& k) {
    Town& c = T(k.town); Person& p = c.P(k.suspect); if (!p.alive || (!p.inTown && !p.away)) { k.stage = CaseStage::Closed; k.verdict = Verdict::Cold; k.closed = today(); return; }
    std::string told; const bool sorry = p.id == k.culprit && rng.chance(0.3f + 0.5f * p.trait[Honesty]); if (sorry) { told = p.given + " stood up before anyone could begin, and said it was true. "; decideOn(k, 1, true, told); return; }
    const float g = weight(k, told); decideOn(k, g, false, told);
  }
  void absent(Case& k) {  // the player had better things to do
    Town& c = T(k.town); ++w.tried; ++w.guilty; k.stage = CaseStage::Closed; k.closed = today(); k.verdict = Verdict::Guilty; k.wrong = k.suspect != k.culprit; if (k.wrong) ++w.wronged; k.sentence = Sentence::Exile; const int32_t e = event(c, Ev::Outlawed, None, c.player_, hall(c), 0, 3); c.noteLife(c.player_, e); r.castOut(k.town, c.player_, 120);
    k.account = "They read your name out three times. You were not there, and that was taken for an answer. You are not welcome in " + c.name() + ".";
  }

  void sit() { for (size_t i = 0; i < w.list.size(); ++i) { Case& k = w.list[i]; if (k.stage == CaseStage::Charged && k.suspect != T(k.town).player_ && today() >= k.trial) tryNow(k); } }
  void hourly(int hour) {
    for (int t = 0; t < r.size(); ++t) look(t);
    for (size_t i = 0; i < w.list.size(); ++i) {
      Case& k = w.list[i]; if (hour == 9) patrol(k); if (k.stage != CaseStage::Charged) continue; Town& c = T(k.town);
      if (k.suspect == c.player_) { if (today() > k.trial || (today() == k.trial && hour >= kTrialEnds)) absent(k); }
    }
    if (hour == 4) { size_t shut = 0; for (const Case& k : w.list) shut += k.stage == CaseStage::Closed; for (size_t i = 0; i < w.list.size() && shut > 150;) { if (w.list[i].stage == CaseStage::Closed && w.list[i].until <= today()) { w.list.erase(w.list.begin() + static_cast<std::ptrdiff_t>(i)); --shut; } else ++i; } }
  }
};

void Region::openCourts(uint64_t seed) { justice_ = std::make_unique<Justice>(); justice_->dice = mix64(seed ^ 0x4c4157ULL); justice_->seen.assign(towns_.size(), 0); for (size_t i = 0; i < towns_.size(); ++i) { Town& t = *towns_[i]; t.justice_ = justice_.get(); justice_->seen[i] = t.nextEvent_ - 1; } }
void Region::verdicts() { Court c(*this); c.sit(); }
void Region::courts(int hour) { Court c(*this); c.hourly(hour); }

// ---------------------------------------------------------------- what the player can do about it

std::string Region::clueText(const Case& c, const Clue& k) const {
  const uint64_t s = mix64(static_cast<uint64_t>(c.id) * 31u + static_cast<uint64_t>(k.kind)); const int v = k.value;
  if (k.kind == ClueKind::Hair) return nth({"A " + std::string(hairText(v)) + " hair, caught on the latch.", "One " + std::string(hairText(v)) + " hair on the sill, too long to belong to anybody who lives here."}, s);
  if (k.kind == ClueKind::Tread) { static const char* const t[] = {"A footprint by the door, small enough to be a child's. It went deeper than a child's would.", "Footprints, neither large nor small. That rules out more people than you would think.", "A footprint you can put your own foot inside, with room left over.", "Claw marks on the step, where a boot should have been."}; return t[clampi(v, 0, 3)]; }
  if (k.kind == ClueKind::Habit) { static const char* const t[kHabits] = {"Pipe ash, still in the shape of the bowl.", "A chewed clove.", "The bolt was forced from the wrong side, by somebody left-handed.", "Scratches on the floor, in rows. Nailed boots.", "A scrap of blue thread, tied in a knot.", "Nutshells. Somebody stood here for a while, waiting.", "A smell of lavender soap, where nobody uses any.", "One clear footprint, and beside it a long smear. They drag a foot."}; return t[clampi(v, 0, kHabits - 1)]; }
  static const char* const dust[kBizKinds] = {"Chaff and dried mud.", "A tuft of raw wool.", "Flour, in a fingerprint.", "Flour, and a smear of dough.", "A thumbprint in lard.", "Fish scales.", "A ring of beer where a cup was put down.", "Bark and sawdust.", "Soot, and a curl of iron.", "Grey rock dust.", "Threads of undyed yarn.", "A bent pin.", "A clean curl of wood shaving.", "A dried leaf that only grows in an apothecary's drawer.", "A scrap of brown wrapping paper, folded very neatly.", "A crumb of mortar.", "A drip of temple wax.", "A spot of lamp oil, the kind the watch buys.", "A blot of good ink.", "Chalk, in the shape of fingers."};
  return dust[clampi(v, 0, kBizKinds - 1)];
}

namespace {
Case* caseOf(Justice& j, int32_t id) { for (Case& c : j.list) if (c.id == id) return &c; return nullptr; }
}  // namespace

std::string Region::caseText(int32_t id) const {
  const Case* k = justice_->find(id); if (!k) return ""; const Town& c = town(k->town); const Event* e = c.findEvent(k->event); const int days = static_cast<int>(now_ / kDay) - k->opened; std::string s = e ? c.describe(*e, k->verdict == Verdict::Guilty ? k->suspect : None) : "Something was done here"; s += days < 1 ? ", today. " : days == 1 ? ", yesterday. " : ", " + std::to_string(days) + " days ago. ";
  if (k->stage == CaseStage::Charged) { const int left = k->trial - static_cast<int>(now_ / kDay); return s + (k->suspect == c.player() ? "You are charged with it" : c.fullName(k->suspect) + " is charged with it") + ", and the trial is " + (left <= 0 ? "today" : left == 1 ? "tomorrow" : "in " + std::to_string(left) + " days") + "."; }
  if (k->stage == CaseStage::Open) return s + "Nobody has been charged.";
  if (k->verdict == Verdict::Cold) return s + "The watch has stopped looking.";
  return s + k->account;
}

float Region::proof(int32_t id, Id who) const {
  const Case* k = justice_->find(id); if (!k || who < 0 || who >= static_cast<Id>(town(k->town).people_.size())) return 0; const Town& c = town(k->town); const Person& p = c.P(who); float s = 0;
  for (const Clue& q : k->clues) if (q.found) s += Court::suits(c, q, p) ? 0.2f : -0.35f;
  for (const Statement& q : k->said) if (q.named == who) s += q.saw ? 0.42f * Court::credence(c, q.who) : -0.45f * Court::credence(c, q.who);
  return clampf(s, 0, 1);
}

DeedResult Region::examine(int32_t id) {
  sync(); Case* k = caseOf(*justice_, id); if (!k || k->place < 0) return {false, "There is nothing to look at."}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "You would have to be in " + town(k->town).name() + "."};
  if (static_cast<int32_t>(now_ / kDay) - k->opened > 12) return {false, "Too many people have walked through since. There is nothing left to find."};
  Town& c = at(player_);
  if (c.P(c.player_).act.place != k->place) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(k->place), ""} : c.goTo(k->place); if (!go.ok) return go; }
  c.advance(40); bool left = false; for (const Clue& q : k->clues) left |= !q.found; if (!left) return {false, "You go over it all again, on your hands and knees. Whatever was here, you have seen it."};
  Court w(*this); const float sharp = 0.72f + 0.1f * charmed(School::Sight); if (!w.rng.chance(sharp)) return {false, "You look for the better part of an hour. Something is not where it should be, and you can't say what."};
  for (Clue& q : k->clues) if (!q.found) { q.found = true; return {true, clueText(*k, q)}; }
  return {false, ""};
}

bool Region::fresh(const Case& c) const { return c.stage != CaseStage::Closed && c.place >= 0 && town(c.town).places()[ix(c.place)].usable() && static_cast<int32_t>(now_ / kDay) - c.opened <= 12; }

// Nothing is left to luck here: the host has drawn it, and the player has found it.
DeedResult Region::pickOut(int32_t id, int clue) {
  sync(); Case* k = caseOf(*justice_, id); if (!k || clue < 0 || clue >= static_cast<int>(k->clues.size())) return {false, "There is nothing to look at."}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "You would have to be in " + town(k->town).name() + "."};
  if (!fresh(*k)) return {false, "Too many people have walked through since. There is nothing left to find."};
  at(player_).advance(3); k->clues[ix(clue)].found = true; return {true, clueText(*k, k->clues[ix(clue)])};
}

DeedResult Region::question(int32_t id, Id who) {
  sync(); Case* k = caseOf(*justice_, id); if (!k) return {false, ""}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "You would have to be in " + town(k->town).name() + "."}; Town& c = at(player_);
  if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_ || !c.P(who).alive || !c.P(who).inTown) return {false, "They are not here to ask."};
  if (c.age(c.P(who)) < 5) return {false, "They tell you about a dog they saw. It was brown."};
  const DeedResult near = c.approach(who); if (!near.ok) return near; if (c.asleep(c.P(who))) return {false, c.P(who).given + " is asleep."}; c.advance(10);
  const Person& p = c.P(who); const Rel* l = c.findRel(who, c.player_); if (l && (l->affection < -25 || l->trust < -35)) return {false, "\"I've nothing to say to you about that. Or about anything.\""};
  for (const Statement& s : k->said) if (s.who == who) return {true, s.saw ? "\"I've told you. It was " + c.fullName(s.named) + ".\"" : "\"I've told you where I was.\""};
  const uint64_t mark = mix64(static_cast<uint64_t>(p.soul) * 17u + static_cast<uint64_t>(k->id) * 7919u);
  if (who != k->culprit) {
    for (const Memory& m : p.memories) if (m.event == k->event && m.firsthand && m.blamed >= 0) { const Id named = m.blamed; const Rel* f = c.findRel(who, named); if (f && f->affection > 60 && p.trait[Honesty] < 0.3f) return {false, "They take too long to answer. \"No. I didn't see anybody. Nobody at all.\""}; k->said.push_back({who, named, true}); return {true, named == c.player_ ? "\"I saw you,\" they say. \"You know I did.\"" : nth({"\"I saw them. It was " + c.fullName(named) + ". I'd swear to it, and I suppose I'll have to.\"", "\"" + c.fullName(named) + ". I thought, that's odd, at this hour. And then I thought no more about it.\""}, mark)}; }
    if (p.trait[Honesty] < -0.3f && mark % 3 == 0) { Id foe = None; float low = -30; for (const Rel& q : p.rels) if (q.affection < low && q.other != c.player_ && Court::about(c, c.P(q.other)) && c.age(c.P(q.other)) >= 15) { low = q.affection; foe = q.other; } if (foe >= 0) { k->said.push_back({who, foe, true}); return {true, "\"" + c.fullName(foe) + ",\" they say, before you have finished asking. \"Who else would it be?\""}; } }  // nothing to do with what they saw
  }
  const Id at_ = Court::whereAt(p, k->when), with = Court::company(c, *k, who); const int clock = static_cast<int>(k->when % kDay); const std::string then = clockText(clock);
  if (who == k->culprit) return {true, nth({"\"At " + then + "? At home. On my own. Why?\"", "\"I was asleep,\" they say. \"You can ask anyone.\" They don't say who.", "\"I went for a walk.\" They look at their hands. \"By myself.\""}, mark)};
  if (p.diary.empty() || p.diary.front().t > k->when) return {true, "\"That long ago? I couldn't tell you where I was yesterday.\""};
  if (at_ < 0) return {true, "\"In bed, like anybody decent,\" they say. \"At " + then + "! Where else?\""};
  const std::string where = c.L(at_).kind == PlaceKind::House ? (c.L(at_).household == p.household ? std::string("at home") : std::string("at a friend's house")) : "at " + c.L(at_).name; if (with < 0) return {true, "\"I was " + where + ". Nobody else was, so you'll have to believe me.\""};
  k->said.push_back({with, who, false}); return {true, "\"I was " + where + ". " + c.fullName(with) + " was there as well. Ask them.\" You do, and it is true."};
}

DeedResult Region::accuse(int32_t id, Id who) {
  sync(); Case* k = caseOf(*justice_, id); if (!k) return {false, ""}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "You would have to be in " + town(k->town).name() + "."}; Town& c = at(player_);
  if (k->stage == CaseStage::Charged) return {false, c.fullName(k->suspect) + " is already charged. Wait for the trial, or speak at it."};
  if (who < 0 || who >= static_cast<Id>(c.people_.size()) || who == c.player_) return {false, "You could simply tell them it was you."};
  if (!Court::about(c, c.P(who))) return {false, "They are out of the watch's reach."};
  if (c.age(c.P(who)) < 14) return {false, "The guard looks at you until you go away."};
  if (k->verdict == Verdict::Guilty && k->suspect == who) return {false, "They have already answered for it."};
  const Id post = c.meetingPlace(PlaceKind::Watch); if (c.P(c.player_).act.place != post) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(post), ""} : c.goTo(post); if (!go.ok) return go; } c.advance(15);
  const float p = proof(id, who), need = k->verdict == Verdict::Guilty ? 0.55f : 0.35f; if (p < need) return {false, k->verdict == Verdict::Guilty ? "\"We have somebody for that,\" the guard says. \"You'd need to bring me a good deal more, to make us say we were wrong.\"" : "The guard writes the name down slowly, and asks if you have anything more than a feeling."};
  for (Id i : c.houseOf(c.P(who)).members) if (i != c.player_) { Rel& l = c.rel(i, c.player_); l.affection = clampf(l.affection - 35, -100, 100); l.trust = clampf(l.trust - 30, -100, 100); }
  const bool again = k->verdict == Verdict::Guilty; Case fresh; if (again) { fresh = *k; fresh.id = justice_->next++; fresh.said = k->said; fresh.wrong = false; fresh.until = 0; justice_->list.push_back(fresh); k = &justice_->list.back(); }
  Court w(*this); k->accuser = true; w.charge(*k, who, false); return {true, "You put what you have on the table. The guard looks at it for a long time, and then reaches for a coat. " + c.fullName(who) + " will stand trial in two days."};
}

DeedResult Region::testify(int32_t id, bool against) {
  sync(); Case* k = caseOf(*justice_, id); if (!k || k->stage != CaseStage::Charged) return {false, "There is no trial to speak at."}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "You would have to be in " + town(k->town).name() + "."}; Town& c = at(player_); if (k->suspect == c.player_) return {false, "You will get your turn."}; if (k->spoken) return {false, "They have what you said, in writing, with your name under it."};
  c.advance(30); const float mine = Court::credence(c, c.player_); k->word = (against ? 0.3f : -0.3f) * mine; k->spoken = true; for (Id i : c.houseOf(c.P(k->suspect)).members) { if (i == c.player_) continue; Rel& l = c.rel(i, c.player_); l.affection = clampf(l.affection + (against ? -20.0f : 16.0f), -100, 100); l.trust = clampf(l.trust + (against ? -15.0f : 14.0f), -100, 100); }
  const std::string n = c.P(k->suspect).given; return {true, against ? "You say it was " + n + ", and they write it down. " + (mine > 0.66f ? "Nobody asks whether you are sure." : "They ask you three times whether you are sure.") : "You say you know " + n + ", and that it can't be true. " + (mine > 0.66f ? "The clerk nods as he writes." : "The clerk writes it down without looking up.")};
}

int32_t Region::summons() const { for (const Case& k : justice_->list) if (k.stage == CaseStage::Charged && k.suspect == town(k.town).player()) return k.id; return -1; }

DeedResult Region::standTrial(Answer how, Id blame) {
  sync(); Case* k = caseOf(*justice_, summons()); if (!k) return {false, "Nobody has charged you with anything."}; const int hour = static_cast<int>(now_ % kDay) / 60, day = static_cast<int>(now_ / kDay); const int32_t id = k->id; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, "The trial is in " + town(k->town).name() + ", and you are not."}; if (day < k->trial || (day == k->trial && hour < kTrialHour)) return {false, "They will hear you " + std::string(day < k->trial - 1 ? "the day after tomorrow" : day < k->trial ? "tomorrow" : "today") + ", from ten o'clock until six."};
  Town& c = at(player_); const Id room = Court::hall(c), me = c.player_; if (how == Answer::Blame && (blame < 0 || blame >= static_cast<Id>(c.people_.size()) || blame == me || !Court::about(c, c.P(blame)) || c.age(c.P(blame)) < 14)) return {false, "Blame whom?"}; if (how == Answer::Bribe && c.houseOf(c.P(me)).coin < 80) return {false, "You don't have the 80 coins it would take."};
  if (c.P(me).act.place != room) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(room), ""} : c.goTo(room); if (!go.ok) return go; } std::string text, told; float away = 0;
  { Court w(*this); k = caseOf(*justice_, id); float g = w.weight(*k, told); const bool did = k->culprit == me;
    if (how == Answer::Confess) { text = did ? "You tell them it was you. Somebody lets out a breath. " : "You tell them it was you, which it wasn't. You will have to remember why you did that. "; w.decideOn(*k, 1, true, text); }
    else {
      if (how == Answer::Deny) { text = did ? "You tell them it wasn't you, and look at the wall above their heads. " : "You tell them it wasn't you, which is the truth, and sounds exactly like a lie. "; g -= 0.05f; }
      else if (how == Answer::Bribe) { const bool taken = c.mayor_ < 0 || c.P(c.mayor_).trait[Honesty] < 0.15f; c.houseOf(c.P(me)).coin -= 80; if (taken) { if (c.mayor_ >= 0) c.houseOf(c.P(c.mayor_)).coin += 80; else c.treasury_ += 80; g -= 0.45f; text = "A purse changes hands in the corridor, and nobody has ever been so interested in the ceiling. "; } else { c.treasury_ += 80; g += 0.3f; text = "The purse is put on the table, in front of everybody, and you are asked what it is for. "; } }
      else { const float p = proof(id, blame); g -= p * 0.7f - (p < 0.15f ? 0.12f : 0.0f); text = p > 0.35f ? "You tell them who it was, and why you think so, and it holds together. " : "You say it was " + c.fullName(blame) + ". It sounds thin, even to you. "; Rel& l = c.rel(blame, me); l.affection = clampf(l.affection - 45, -100, 100); l.trust = clampf(l.trust - 45, -100, 100); }
      w.decideOn(*k, g, false, told + text);
    }
    k = caseOf(*justice_, id); text = k->account; if (k->verdict == Verdict::Guilty) { if (k->sentence == Sentence::Stocks) { away = 7; text += " You stand there until dusk. A child brings you an apple, and then thinks better of it and throws it."; } else if (k->sentence == Sentence::Labour || k->sentence == Sentence::Prison) { away = static_cast<float>(std::min(40, std::max(1, k->until - day))) * 24; text += k->sentence == Sentence::Labour ? " You mend the town's road, with the town walking past on it." : " There is one window, and you learn everything that can be learned from it."; } else if (k->sentence == Sentence::Noose) { life_->dying = day + 1; life_->how = DeathBy::Rope; text += " It will be tomorrow. They let you write a letter."; } } }
  if (away > 0) { if (away > 12) { const Id cell = c.meetingPlace(PlaceKind::Watch); if (c.placed_) c.placePlayer(cell); else c.goTo(cell); } else c.advance(1); sync(); advance(static_cast<int>(away * 60)); } return {true, text};
}

// Who comes to a trial: whoever has to, whoever minds how it ends, and whoever has nothing better to do.
float Town::trialPull(const Person& p, const Gathering& g) const {
  const Case* k = justice_ ? justice_->find(g.ref) : nullptr; if (!k || k->stage != CaseStage::Charged || ageOn(p, today()) < 10) return 0; if (p.id == g.a) return 200; if (p.id == mayor_) return 98; if (p.visitor) return 0;
  if (p.business >= 0 && B(p.business).kind == BizKind::Watch) { int before = 0; for (Id i : B(p.business).staff) if (i < p.id && i != mayor_) ++before; if (before < 2) return 96; }
  if (p.id == g.b) return 94;
  for (const Statement& s : k->said) if (s.who == p.id) return 92;
  for (const Memory& m : p.memories) if (m.event == k->event && m.firsthand && m.blamed == g.a) return 92;
  float tie = 0; for (Id who : {g.a, g.b}) if (who >= 0) { if (related(p, P(who))) return 90; if (const Rel* r = findRel(p.id, who)) tie = std::max(tie, r->affection); } if (tie > 64) return 74 + tie * 0.15f;
  const int idle = (p.business < 0 ? 9 : 3) + static_cast<int>(p.trait[Sociability] * 4) + (k->kind == Ev::Murdered ? 8 : 0); return static_cast<int>(mix64(static_cast<uint64_t>(p.soul) * 131u + static_cast<uint64_t>(k->id)) % 100) < (scale_ > 0.7f ? (idle + 1) / 2 : idle) ? 76.0f : 0.0f;
}

// ---------------------------------------------------------------- talk

std::string Town::lawTalk(const Person& p) const {
  if (!justice_) return "We keep the peace ourselves, mostly.";
  const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 389u + static_cast<uint64_t>(today() / 3)); const int a = age(p); const Case *hot = nullptr, *old = nullptr;
  for (const Case& k : justice_->list) { if (k.town != index_ || k.suspect == p.id) { if (k.town == index_ && k.suspect == p.id && k.verdict == Verdict::Guilty) return k.wrong ? "They stood me up in that hall, and I told them the truth, and it made no difference. I didn't do it. I've stopped saying so." : "I did it, and I paid for it. I'd like that to be the end of it."; continue; } if (k.stage != CaseStage::Closed) hot = &k; else if (k.verdict != Verdict::Cold && today() - k.closed < 60) old = &k; }
  if (a < 11) return hot ? "We're playing watch and robbers. I'm always the robber, because I'm fastest." : "My friend got put in the stocks once. It was only for a game.";
  if (hot && hot->stage == CaseStage::Charged) { const std::string n = hot->suspect == player_ ? "you" : fullName(hot->suspect); const Rel* l = findRel(p.id, hot->suspect); const float like = l ? l->affection : 0; if (hot->suspect == player_) return like > 20 ? "I don't believe a word of it. I'll say so, too, if they ask me." : "You've some nerve, standing there. They'll hear you in the hall, and then we'll see."; return like > 25 ? n + "? Never. I've known them years. Somebody wants to look a bit harder." : like < -15 ? "It'll be " + n + ". It's always going to be " + n + ". I could have told them that for nothing." : "They've got " + n + " for it. I'd want to hear it from somebody who saw."; }
  if (hot) { static const char* const t[] = {"Somebody did it, and they're buying bread next to me, aren't they? That's what I can't get past.", "The Black Hand, people say. People say that about a missing bucket.", "The watch have been over it twice. They found a bit of something, and they won't say what.", "I've started locking the door. I had to go out and buy a lock."}; return hot->kind == Ev::Murdered && s % 2 ? "There's one less at the table in that house, and nobody's answered for it. I'd give something to know why." : t[s % 4]; }
  if (old) { const std::string n = old->suspect == player_ ? "You" : fullName(old->suspect); return old->verdict == Verdict::Innocent ? n + " walked. Well. Either they didn't do it, or they've a lot of friends. I've nothing against friends." : old->sentence == Sentence::Noose ? "I went to the square that day, and I wish I hadn't. It doesn't put anything back." : p.trait[Kindness] > 0.2f ? n + " got what the law says. I still took a pie round to the family." : "They had " + n + " up in the hall for it. Quite right. I'd have gone further."; }
  static const char* const t[] = {"It's quiet. The watch mostly find hats.", "What counts in that hall is who saw it, and who likes you. I'd look after both.", "If you've stolen, say so. They go easier. If you haven't, well. Be popular.", "There's the Five Hands, and there's the rest of us keeping out of the way."}; return t[s % 4];
}

bool Region::justiceSound() const {
  const Justice& j = *justice_; if (j.seen.size() != towns_.size() || j.list.size() > 20000 || j.next < 1) return false; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; };
  for (size_t i = 0; i < j.list.size(); ++i) {
    const Case& c = j.list[i]; if (c.town < 0 || c.town >= size() || c.kind >= Ev::Count || c.stage > CaseStage::Closed || c.verdict > Verdict::Cold || c.sentence >= Sentence::Count || !ok(c.word, -1, 1) || c.clues.size() > 8 || c.id < 1 || c.id >= j.next || (i && j.list[i - 1].id >= c.id) || c.when < 0) return false;
    const Town& t = town(c.town); const Id n = static_cast<Id>(t.people_.size()); const auto who = [&](Id p, bool none) { return p == None ? none : p >= 0 && p < n; }; if (!who(c.culprit, true) || !who(c.victim, true) || !who(c.suspect, c.stage == CaseStage::Open || c.verdict == Verdict::Cold) || c.place < None || c.place >= static_cast<Id>(t.places_.size()) || (c.suspect >= 0 && t.P(c.suspect).household < 0 && c.stage == CaseStage::Charged)) return false;
    for (const Clue& k : c.clues) if (k.kind >= ClueKind::Count || k.value >= (k.kind == ClueKind::Trade ? kBizKinds : 8)) return false;
    for (const Statement& s : c.said) if (!who(s.who, false) || !who(s.named, false)) return false;
  }
  return true;
}

}  // namespace hz
