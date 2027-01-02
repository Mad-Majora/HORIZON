// The Five Hands at work: who belongs, what they are asked to do, and what becomes of it.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
size_t ix(int i) { return static_cast<size_t>(i); }
std::string coin(float c) { const int n = static_cast<int>(c + 0.5f); return std::to_string(n) + (n == 1 ? " coin" : " coins"); }
std::string up(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string nth(const std::vector<std::string>& v, uint64_t s) { return v[static_cast<size_t>(s % v.size())]; }
constexpr float kShare = 0.2f;                      // what the Hand keeps of every contract
bool live(const Job& j) { return j.state == JobState::Open || j.state == JobState::Taken; }
}  // namespace

const char* handName(Hand h) { static const char* const n[] = {"the Black Hand", "the Red Hand", "the Gray Hand", "the Blue Hand", "the Gold Hand"}; return n[clampi(static_cast<int>(h), 0, kHands - 1)]; }
const char* handTrade(Hand h) { static const char* const n[] = {"thieves", "assassins", "mercenaries", "mages", "merchants"}; return n[clampi(static_cast<int>(h), 0, kHands - 1)]; }
const char* handRank(int r) { static const char* const n[] = {"", "newcomer", "trusted", "inner circle"}; return n[clampi(r, 0, 3)]; }

struct Broker {
  Region& r; Guilds& w; Rng rng{1};
  explicit Broker(Region& region) : r(region), w(*region.guilds_) { rng.s = w.dice; }
  ~Broker() { w.dice = rng.s; }
  Broker(const Broker&) = delete;
  Broker& operator=(const Broker&) = delete;

  Town& T(int i) { return *r.towns_[ix(i)]; }
  int32_t today() const { return static_cast<int32_t>(r.now_ / kDay); }
  int homeOf(int32_t soul) const { return soul == kPlayerSoul ? r.player_ : soul < 0 ? -1 : r.homeOf(soul); }
  Person* who(int32_t soul) { const int t = homeOf(soul); if (t < 0 || t >= r.size()) return nullptr; const Id i = soul == kPlayerSoul ? T(t).player_ : T(t).localOf(soul); return i < 0 ? nullptr : &T(t).P(i); }
  std::string nameOf(int32_t soul) { const int t = homeOf(soul); const Person* p = who(soul); return p ? T(t).fullName(p->id) : "nobody"; }
  static bool free(const Town& c, const Person& p) { return c.resident(p) && p.household >= 0 && p.jailUntilDay <= c.today(); }
  void note(const std::string& s) { w.notes.push_back({today(), s}); if (w.notes.size() > 40) w.notes.erase(w.notes.begin()); }
  void lean(Hand h, float v) { float& s = w.standing[static_cast<size_t>(h)]; s = clampf(s + v, -100, 100); uint8_t& k = w.rank[static_cast<size_t>(h)]; if (k) { k = s >= 70 ? 3 : s >= 35 ? 2 : 1; if (s < -10) k = 0; } }

  // ---- who belongs
  float suits(const Town& c, const Person& p, Hand h) const {
    const int a = c.age(p); if (a < 19 || a > 66 || p.player) return -9; const BizKind b = p.business >= 0 ? c.B(p.business).kind : BizKind::Count; const float luck = static_cast<float>(mix64(static_cast<uint64_t>(p.soul) * 41u + static_cast<uint64_t>(h)) % 1000) * 0.001f;
    if (hiddenHand(h) && b == BizKind::Watch) return -9;
    switch (h) {
      case Hand::Black: return -p.trait[Honesty] + p.trait[Openness] * 0.2f + (p.joblessDays > 15 ? 0.4f : 0.0f) + luck * 0.5f - 0.3f;
      case Hand::Red: return p.trait[Courage] * 0.5f - p.trait[Kindness] - p.trait[Honesty] * 0.3f + luck * 0.4f - 0.6f;
      case Hand::Gray: return a > 50 ? -9 : p.trait[Courage] + (p.joblessDays > 5 ? 0.5f : 0.0f) + (p.business >= 0 && c.B(p.business).owner == p.id ? -1.0f : 0.0f) + luck * 0.5f - 0.4f;
      case Hand::Blue: { const Mage* m = r.magic_->find(p.soul); return m && m->renown == Renown::Known ? 0.5f + luck : -9; }
      default: return p.business >= 0 && c.B(p.business).owner == p.id && !c.B(p.business).civic && c.houseOf(p).coin > 150 ? p.trait[Ambition] + luck + 0.3f : -9;
    }
  }
  int wanted(const Town& c, Hand h) const { const float n = c.scale_; switch (h) { case Hand::Black: return 1 + static_cast<int>(n * 3); case Hand::Red: return n > 0.8f ? 1 + static_cast<int>(n * 0.5f) : 0; case Hand::Gray: return 1 + static_cast<int>(n * 2.5f); case Hand::Blue: return 1 + static_cast<int>(n); default: return 1 + static_cast<int>(n * 1.5f); } }
  void recruit(int t, Hand h, int most) {
    Town& c = T(t); if (c.stats().population < 30) return; int have = 0; for (const HandMember& m : w.members) have += m.hand == h && homeOf(m.soul) == t;
    for (; have < wanted(c, h) && most > 0; ++have, --most) { Id best = None; float top = 0; for (const Person& p : c.people_) { if (!free(c, p) || w.member(p.soul)) continue; const float s = suits(c, p, h); if (s > top) { top = s; best = p.id; } } if (best < 0) return; w.members.push_back({c.P(best).soul, h, static_cast<uint8_t>(have ? 1 : 3), today(), 0}); }
  }
  void tidy() {  // the dead, and those who have gone where nobody can find them
    w.members.erase(std::remove_if(w.members.begin(), w.members.end(), [&](const HandMember& m) { const Person* p = who(m.soul); return !p || !p->alive || p->player; }), w.members.end());
    for (Hand h : {Hand::Black, Hand::Red}) for (const HandMember& m : w.members) if (m.hand == h && m.rank > 1) {  // money opens most doors, if nobody is waiting behind them for a trial
      Person* p = who(m.soul); const int t = homeOf(m.soul); float& purse = w.purse[static_cast<size_t>(h)]; if (!p || p->jailUntilDay <= today() + 5 || purse < 80) continue; bool charged = false; for (const Case& k : r.justice_->list) charged = charged || (k.town == t && k.suspect == p->id && k.stage == CaseStage::Charged);
      if (charged || !rng.chance(0.2f)) continue;
      purse -= 80; T(t).treasury_ += 80; p->jailUntilDay = 0; T(t).scheduleWake(*p, std::max(T(t).now_ + 3, p->arriveT)); }
  }

  // ---- what people want done, and can pay for
  bool taken(int t, JobKind k, int32_t target, Id place) const { for (const Job& j : w.jobs) if (live(j) && j.town == t && j.kind == k && (target >= 0 ? j.target == target : j.place == place)) return true; return false; }
  int count(int t, JobKind k) const { int n = 0; for (const Job& j : w.jobs) n += live(j) && j.town == t && j.kind == k; return n; }
  Job* post(int t, JobKind k, Id client, float pay, int days) {
    Town& c = T(t); if (client >= 0) { float& purse = c.houseOf(c.P(client)).coin; if (purse < pay) return nullptr; purse -= pay; }
    Job j; j.id = w.next++; j.kind = k; j.town = static_cast<int16_t>(t); j.client = client >= 0 ? c.P(client).soul : -1; j.pay = pay; j.posted = today(); j.due = today() + days; w.jobs.push_back(j); return &w.jobs.back();
  }
  static bool adult(const Town& c, const Person& p) { return free(c, p) && c.age(p) >= 18; }
  void ask(int t, JobKind k) {
    Town& c = T(t); const int n = static_cast<int>(c.people_.size()); if (!n) return; const int from = rng.below(n); bool any = false; for (const HandMember& m : w.members) any = any || (m.hand == handOf(k) && homeOf(m.soul) == t); if (!any) return;
    for (int i = 0; i < n; ++i) {
      const Person& p = c.P((from + i) % n); if (!adult(c, p) || (c.player_ >= 0 && p.household == c.P(c.player_).household)) continue;  // nobody spends the player's money for them
      const float purse = c.houseOf(p).coin;
      switch (k) {
        case JobKind::Kill: {
          if (purse < 220 || p.trait[Kindness] > -0.05f) break;
          const Rel* worst = nullptr; for (const Rel& q : p.rels) { const Person& o = c.P(q.other); if (q.affection < -52 && (!worst || q.affection < worst->affection) && (o.player ? c.player_ == o.id && q.affection < -68 : adult(c, o)) && !c.related(p, o)) worst = &q; } if (!worst) break;
          const Person& o = c.P(worst->other); const HandMember* m = w.member(o.soul); if ((m && m->hand == Hand::Red) || (o.player && w.rank[static_cast<size_t>(Hand::Red)])) break; if (Job* j = post(t, k, p.id, std::floor(std::min(420.0f, purse * 0.45f)), 30)) { j->target = o.soul; w.lastKilling = today(); } return; }
        case JobKind::Curse: {
          if (purse < 60 || p.trait[Kindness] > 0.1f) break;
          for (const Rel& q : p.rels) { const Person& o = c.P(q.other); if (q.affection < -32 && !o.player && adult(c, o) && !taken(t, k, o.soul, None)) { if (Job* j = post(t, k, p.id, 30, 20)) j->target = o.soul; return; } } break; }
        case JobKind::Steal: {
          if (purse < 50) break;
          const bool thief = w.member(p.soul) && w.member(p.soul)->hand == Hand::Black; Id shop = None; for (const Business& b : c.businesses_) { if (!b.open || b.civic || b.owner < 0 || b.owner == p.id || b.place < 0 || b.coin < 90) continue; const Rel* q = c.findRel(p.id, b.owner); if (!thief && !(q && q->affection < -25 && p.trait[Honesty] < 0.1f)) continue; if (c.P(b.owner).player || taken(t, k, -1, b.place)) continue; if (shop < 0 || rng.chance(0.3f)) shop = b.id; }
          if (shop >= 0) { if (Job* j = post(t, k, thief ? None : p.id, thief ? 0.0f : 35.0f, 14)) j->place = c.B(shop).place; return; } break; }
        case JobKind::Guard: {
          if (p.business < 0 || c.B(p.business).owner != p.id || c.B(p.business).civic || purse < 60 || p.player) break;
          const Id at = c.B(p.business).place; if (at < 0 || taken(t, k, -1, at)) break; bool shaken = false; for (size_t e = c.events_.size(); e-- > 0 && c.events_[e].t > c.now_ - 12 * kDay;) { const Event& x = c.events_[e]; if ((x.kind == Ev::Theft && x.place == at) || (x.kind == Ev::Threat && x.b == p.id) || (x.kind == Ev::Extorted && x.b == p.id) || (x.kind == Ev::Fire && x.place == at)) { shaken = true; break; } } if (!shaken) break;
          if (Job* j = post(t, k, p.id, 24, 10)) j->place = at;
          return; }
        case JobKind::Find: {
          for (const Case& q : r.justice_->list) { if (q.town != t || (q.stage != CaseStage::Open && q.verdict != Verdict::Cold) || today() - q.opened > 40 || q.victim < 0 || q.culprit < 0 || q.culprit == c.player_) continue; if (q.victim != p.id && !(!c.P(q.victim).alive && c.related(p, c.P(q.victim)))) continue; bool up_ = false; for (const Job& j : w.jobs) up_ = up_ || (live(j) && j.kind == k && j.ref == q.id); const float pay = q.kind == Ev::Murdered ? 120.0f : q.kind == Ev::Fire ? 70.0f : 30.0f; if (up_ || purse < pay * 1.3f) continue; if (Job* j = post(t, k, p.id, pay, 30)) { j->ref = q.id; j->place = q.place; } return; } break; }
        case JobKind::Mend: {
          if (purse < 40) break;
          for (Id m : c.houseOf(p).members) { const Person& o = c.P(m); if (!o.alive || !o.inTown || (o.illness < 0.3f && o.injury < 0.35f) || o.player || taken(t, k, o.soul, None)) continue; if (Job* j = post(t, k, p.id, 22, 9)) j->target = o.soul; return; } break; }
        case JobKind::Carry: {
          if (p.business < 0 || c.B(p.business).owner != p.id || c.B(p.business).civic || purse < 80) break;
          const int to = rng.below(r.size()); if (to == t) return; const int far = r.minutesBetween(t, to); if (far < 0 || far > 900) return; const Town& d = r.town(to); if (d.people_.empty()) return; const Person& o = d.P(rng.below(static_cast<int>(d.people_.size()))); if (!adult(d, o) || o.business < 0) return;
          if (Job* j = post(t, k, p.id, std::floor(14 + static_cast<float>(far) * 0.04f), 14)) { j->to = static_cast<int16_t>(to); j->target = o.soul; j->sum = std::floor(40 + rng.unit() * 90); } return; }
        case JobKind::Collect: {  // somebody in this town owes them
          for (const Person& o : c.people_) { if (!adult(c, o) || o.id == p.id || o.household == p.household) continue; const Rel* q = c.findRel(o.id, p.id); if (!q || q->debt < 20 || c.houseOf(o).coin < q->debt * 0.8f || taken(t, k, o.soul, None) || purse < 10) continue; const float sum = q->debt; if (Job* j = post(t, k, p.id, std::floor(4 + sum * 0.2f), 20)) { j->target = o.soul; j->sum = sum; } return; } return; }
        default: return;
      }
    }
  }

  // ---- settling up
  void finish(Job& j, bool well) {
    const size_t h = static_cast<size_t>(handOf(j.kind)); const bool me = j.taker == kPlayerSoul; j.state = well ? JobState::Done : JobState::Failed; float pot = j.pay; j.pay = 0;
    if (well) {
      ++w.done[h]; const float keep = std::floor(pot * (me && !w.rank[h] ? kShare + 0.1f : kShare)); w.purse[h] += keep; float pay = pot - keep; if (me && w.rank[h] > 1) { const float more = std::min(w.purse[h], std::floor(pot * 0.15f * static_cast<float>(w.rank[h] - 1))); w.purse[h] -= more; pay += more; }
      if (Person* p = who(j.taker); p && p->household >= 0) T(homeOf(j.taker)).houseOf(*p).coin += pay; else w.purse[h] += pay;
      if (me) { ++w.mine[h]; lean(handOf(j.kind), j.kind == JobKind::Kill ? 18.0f : j.kind == JobKind::Find ? 14.0f : 8.0f); } else for (HandMember& m : w.members) if (m.soul == j.taker) { if (++m.done > 6 && m.rank < 2) m.rank = 2; }
      const int t = homeOf(j.client); Person* p = me && j.client >= 0 ? who(j.client) : nullptr; if (p && !hiddenHand(handOf(j.kind)) && t == r.player_) { Rel& l = T(t).rel(p->id, T(t).player_); l.affection = clampf(l.affection + 8, -100, 100); l.trust = clampf(l.trust + 12, -100, 100); }
      return;
    }
    Person* p = who(j.client); if (p && p->alive && p->household >= 0) T(homeOf(j.client)).houseOf(*p).coin += pot; else w.purse[h] += pot; if (me) lean(handOf(j.kind), -12);
  }
  std::string paid(const Job& j, float before) { const Person* p = who(j.taker); const float got = p && p->household >= 0 ? T(homeOf(j.taker)).houseOf(*p).coin - before : 0; return got >= 1 ? " You are paid " + coin(got) + "." : ""; }

  // Somebody dies, and whether anybody saw who did it is a matter of luck.
  void kill(int t, Id by, Id them, bool out) {
    Town& c = T(t); const Id at = c.P(them).act.place; const int32_t e = c.happen(Ev::Murdered, out ? by : None, them, at, out ? 0 : static_cast<float>(by + 1), 3); c.noteLife(them, e); if (out) c.witness(e, at);
    for (Id q : std::vector<Id>(c.houseOf(c.P(them)).members)) if (q != them) c.learn(c.P(q), e, out ? by : None, None, 0, 1);
    for (int n = 12, k = 0; n > 0 && k < 50; ++k) { Person& p = c.people_[ix(rng.below(static_cast<int>(c.people_.size())))]; if (c.resident(p) && p.id != by && p.id != them) { c.learn(p, e, out ? by : None, None, 0, 0.75f); --n; } }
    c.die(c.P(them)); ++w.killed;
  }
  void escape(int t, Id by, Id them, bool out, float hurt) {  // they live, and now they know
    Town& c = T(t); Person& p = c.P(them); const int32_t e = c.happen(Ev::Attempted, out ? by : None, them, p.act.place, out ? 0 : static_cast<float>(by + 1), 2); c.noteLife(them, e); c.learn(p, e, out ? by : None, None, 0, 1); if (out) c.witness(e, p.act.place);
    r.harm(t, them, p.player ? r.turned(hurt) : hurt); if (!p.player) c.interrupt(p, 2); ++w.foiled;
  }

  // ---- members earn their keep
  void carryOut(Job& j) {
    const int t = j.town; Town& c = T(t); Person* m = who(j.taker); if (!m || !m->alive || homeOf(j.taker) != t || !free(c, *m)) { j.state = JobState::Open; j.taker = -1; return; } const Id by = m->id;
    Id them = j.target >= 0 && j.target != kPlayerSoul ? c.localOf(j.target) : None; if (them >= 0 && c.P(them).household < 0) them = None;
    switch (j.kind) {
      case JobKind::Steal: {
        for (const Job& g : w.jobs) if (live(g) && g.kind == JobKind::Guard && g.place == j.place && g.town == t && g.taker >= 0) { caught(t, by); finish(j, false); return; }
        const int32_t e = c.nextEvent_; c.commitTheft(c.P(by), j.place); finish(j, c.nextEvent_ != e); return; }
      case JobKind::Kill: {
        if (j.target == kPlayerSoul) { comeForYou(j, by); return; }
        if (them < 0 || !c.resident(c.P(them)) || c.P(them).jailUntilDay > today()) { finish(j, false); return; }
        if (rng.chance(0.56f - c.P(them).trait[Courage] * 0.12f - (j.missed ? 0.15f : 0.0f))) { kill(t, by, them, rng.chance(0.3f)); finish(j, true); return; }
        escape(t, by, them, rng.chance(0.4f), 0.3f); if (++j.missed > 1) finish(j, false); else { j.due = today() + 14; } return; }
      case JobKind::Guard: finish(j, true); return;
      case JobKind::Find: for (Case& q : r.justice_->list) if (q.id == j.ref) for (Clue& k : q.clues) if (!k.watch) { k.watch = true; break; } j.due = std::max(j.due, today() + 3); return;  // and the watch takes it from there
      case JobKind::Mend: if (them >= 0 && c.P(them).alive && c.P(them).inTown) { Person& p = c.P(them); p.illness *= 0.35f; p.injury *= 0.5f; p.health = clampf(p.health + 15, 0, 100); finish(j, true); } else finish(j, false); return;
      case JobKind::Curse: if (them >= 0 && c.P(them).alive && c.P(them).inTown) { Person& p = c.P(them); p.joy = clampf(p.joy - 35, 0, 100); p.rest = clampf(p.rest - 30, 0, 100); const int32_t e = c.happen(Ev::Cursed, None, them, c.houseOf(p).home, static_cast<float>(by + 1), 1); c.learn(p, e, None, None, 0, 1); finish(j, true); } else finish(j, false); return;
      case JobKind::Carry: finish(j, true); return;
      default: { if (them < 0 || !collect(j, them, 0.7f)) finish(j, false); return; }
    }
  }
  bool collect(Job& j, Id them, float chance) {
    Town& c = T(j.town); Person& p = c.P(them); float& purse = c.houseOf(p).coin; if (purse < j.sum || !rng.chance(chance)) return false; purse -= j.sum; settle(j, them); finish(j, true); return true;
  }
  void settle(const Job& j, Id them) { Town& c = T(j.town); const Id to = c.localOf(j.client); if (to >= 0 && c.P(to).household >= 0) { c.houseOf(c.P(to)).coin += j.sum; if (c.findRel(them, to)) c.rel(them, to).debt = 0; } }
  void caught(int t, Id by) { Town& c = T(t); Person& p = c.P(by); const int32_t e = c.happen(Ev::Arrest, by, None, c.findPlace(PlaceKind::Watch, None), 0, 2); c.noteLife(by, e); p.jailUntilDay = today() + 12; c.scheduleWake(p, std::max(c.now_ + 3, p.arriveT)); }

  // ---- and now and then the contract is the player
  float watchful() const { const Town& c = r.town(r.player_); const Person& p = c.P(c.player_); return clampf(0.34f + r.armed() * 0.28f + p.trait[Courage] * 0.05f + (p.household >= 0 && c.houseOf(p).members.size() > 1 ? 0.08f : 0.0f) + (p.act.place >= 0 ? c.warded(p.act.place) * 0.25f : 0.0f) - p.injury * 0.3f, 0.1f, 0.92f); }
  void comeForYou(Job& j, Id by) {
    Town& c = T(j.town); if (r.player_ != j.town || r.outside_ || r.depths_->inside >= 0 || c.P(c.player_).away) { j.due = today() + 2; if (++j.missed > 15) finish(j, false); return; }
    const Id me = c.player_; const HandMember* m = w.member(c.P(by).soul); const Hand h = m ? m->hand : Hand::Red; const std::string n = c.fullName(by);
    if (rng.chance(watchful())) { escape(j.town, by, me, true, 0.08f); r.harm(j.town, by, 0.45f); w.found[ix(j.town)] = static_cast<uint8_t>(w.found[ix(j.town)] | 1u << static_cast<int>(h)); note("Somebody came for you in the night, and you were awake. It was " + n + ". They left in a hurry, and not in one piece."); j.taker = -1; finish(j, false); w.standing[static_cast<size_t>(h)] = std::max(w.standing[static_cast<size_t>(h)], -35.0f); return; }
    const bool grave = c.P(me).injury > 0.6f; escape(j.town, by, me, false, 0.5f); if (grave) { r.life_->dying = today() + 1; r.life_->how = DeathBy::Knife; } j.taker = -1; const bool paidFor = j.client >= 0; finish(j, paidFor); w.standing[static_cast<size_t>(h)] = std::max(w.standing[static_cast<size_t>(h)], -20.0f);
    note(std::string("You wake up on the floor, and it hurts. Somebody was in the room. ") + (paidFor ? "On the table is a strip of red cloth." : "On the table there is a note. It says: \"Settled.\"") + (grave ? " You were hurt already. You will not see another morning." : ""));
  }
  void grudges() {
    if (r.player_ < 0) return;
    for (Hand h : {Hand::Black, Hand::Red}) {
      if (w.standing[static_cast<size_t>(h)] > -40 || !rng.chance(0.09f)) continue;
      bool on = false; for (const Job& j : w.jobs) on = on || (live(j) && j.target == kPlayerSoul); if (on) continue;
      for (const HandMember& m : w.members) { const Person* p = who(m.soul); if (m.hand != h || !p || homeOf(m.soul) != r.player_ || !free(T(r.player_), *p)) continue; const int32_t soul = m.soul; Job* j = post(r.player_, JobKind::Kill, None, 0, 20); j->target = kPlayerSoul; j->taker = soul; j->state = JobState::Taken; j->due = today() + 1 + rng.below(4); note(std::string("A hand has been painted on your door, in ") + (h == Hand::Red ? "red" : "black") + "."); return; } }
  }

  void hourly(int hour) {
    if (hour == 5) {
      tidy(); const Date d = dateOf(r.now_); if (d.weekday == 1) for (int t = 0; t < r.size(); ++t) for (int h = 0; h < kHands; ++h) if (rng.chance(0.35f)) recruit(t, static_cast<Hand>(h), 1);
      for (int t = 0; t < r.size(); ++t) { static const float often[] = {0.05f, 0.02f, 0.30f, 0.45f, 0.30f, 0.025f, 0.10f, 0.15f}; static const int most[] = {2, 1, 2, 3, 3, 1, 2, 2}; const float size = clampf(T(t).scale_, 0.3f, 1.6f); for (int k = 0; k < static_cast<int>(JobKind::Count); ++k) { const JobKind q = static_cast<JobKind>(k); if (q == JobKind::Kill && today() - w.lastKilling < 75) continue; const bool go = rng.chance(often[k] * size); if (go && count(t, q) < most[k]) ask(t, q); } }
      for (Job& j : w.jobs) if (j.state == JobState::Open && today() - j.posted > 3 && rng.chance(j.kind == JobKind::Mend ? 0.45f : 0.16f)) { std::vector<int32_t> can; for (const HandMember& m : w.members) { const Person* p = who(m.soul); bool busy = false; for (const Job& o : w.jobs) busy = busy || (o.state == JobState::Taken && o.taker == m.soul); if (m.hand == handOf(j.kind) && !busy && p && homeOf(m.soul) == j.town && free(T(j.town), *p) && m.soul != j.target && m.soul != j.client) can.push_back(m.soul); } if (can.empty()) continue; j.taker = can[ix(rng.below(static_cast<int>(can.size())))]; j.state = JobState::Taken; j.due = today() + 1 + rng.below(5); }
      grudges();
    }
    if (hour == 2) for (size_t i = 0; i < w.jobs.size(); ++i) if (w.jobs[i].state == JobState::Taken && w.jobs[i].taker != kPlayerSoul && w.jobs[i].due <= today()) { Job j = w.jobs[i]; carryOut(j); w.jobs[i] = j; }
    if (hour == 11 || hour == 19) for (Job& j : w.jobs) if (live(j)) check(j);
    if (hour == 4) w.jobs.erase(std::remove_if(w.jobs.begin(), w.jobs.end(), [&](const Job& j) { return !live(j) && today() - j.due > 5; }), w.jobs.end());
  }
  void check(Job& j) {
    const bool me = j.taker == kPlayerSoul;
    if (j.kind == JobKind::Find) for (const Case& q : r.justice_->list) if (q.id == j.ref || (q.town == j.town && q.place == j.place && r.justice_->find(j.ref) && q.event == r.justice_->find(j.ref)->event)) if (q.verdict == Verdict::Guilty && !q.wrong) { const bool mine = q.accuser; if (!mine && j.taker < 0) { finish(j, false); return; } if (mine) j.taker = kPlayerSoul; const Person* p = mine ? who(kPlayerSoul) : nullptr; const float had = p ? T(r.player_).houseOf(*p).coin : 0; finish(j, !me || mine); if (mine) note(up(handName(Hand::Gray)) + " paid the bounty: you found the right person, and the court agreed." + paid(j, had)); return; }
    const bool gone = (j.kind == JobKind::Kill || j.kind == JobKind::Curse || j.kind == JobKind::Collect || j.kind == JobKind::Carry || j.kind == JobKind::Mend) && j.target != kPlayerSoul && [&] { const Person* p = who(j.target); return !p || !p->alive || (j.kind != JobKind::Carry && homeOf(j.target) != j.town); }();
    if (!gone && today() <= j.due + (me ? 0 : 1)) return;
    if (me) note(gone ? "One of your contracts came to nothing. " + nameOf(j.target) + " is not there any more." : "You let a contract run out. " + up(handName(handOf(j.kind))) + " noticed.");
    if (gone) { const float had = w.standing[static_cast<size_t>(handOf(j.kind))]; finish(j, false); w.standing[static_cast<size_t>(handOf(j.kind))] = had; } else finish(j, false);
  }
  Job* job(int32_t id) { for (Job& j : w.jobs) if (j.id == id) return &j; return nullptr; }
};

void Region::openHands(uint64_t seed) {
  guilds_ = std::make_unique<Guilds>(); guilds_->dice = mix64(seed ^ 0x48414e44ULL); guilds_->found.assign(towns_.size(), 0); guilds_->lastKilling = static_cast<int32_t>(now_ / kDay) - 50; for (auto& t : towns_) t->guilds_ = guilds_.get();
  Broker b(*this); for (int t = 0; t < size(); ++t) for (Hand h : {Hand::Blue, Hand::Gold, Hand::Red, Hand::Black, Hand::Gray}) b.recruit(t, h, 99);
}
void Region::handsHourly(int hour) { Broker b(*this); b.hourly(hour); }

// ---------------------------------------------------------------- what the player sees

std::vector<Id> Region::handPeople(Hand h) const {
  std::vector<Id> out; if (player_ < 0 || outside_ || h >= Hand::Count) return out; const Guilds& w = *guilds_; if (hiddenHand(h) && !w.rank[static_cast<size_t>(h)] && !(w.found[ix(player_)] >> static_cast<int>(h) & 1)) return out;
  const Town& c = town(player_); for (const HandMember& m : w.members) if (m.hand == h && homeOf(m.soul) == player_) { const Id i = c.localOf(m.soul); if (i >= 0 && c.P(i).alive) out.push_back(i); } return out;
}

std::vector<int32_t> Region::jobsHere() const {  // first what the player has taken on, wherever it is
  std::vector<int32_t> out; if (player_ < 0) return out; const Guilds& w = *guilds_; for (const Job& j : w.jobs) if (j.state == JobState::Taken && j.taker == kPlayerSoul) out.push_back(j.id);
  if (!outside_) for (const Job& j : w.jobs) if (j.state == JobState::Open && j.town == player_ && j.target != kPlayerSoul && j.client != kPlayerSoul) { const Hand h = handOf(j.kind); if (w.rank[static_cast<size_t>(h)] || (!hiddenHand(h) && !handPeople(h).empty())) out.push_back(j.id); }
  return out;
}

std::string Region::jobTitle(int32_t id) const {
  const Job* j = guilds_->find(id); if (!j) return ""; const Town& c = town(j->to >= 0 ? j->to : j->town); const Id i = j->target == kPlayerSoul ? c.player_ : j->target >= 0 ? c.localOf(j->target) : None; const std::string n = i >= 0 ? c.fullName(i) : "somebody", shop = j->place >= 0 ? c.L(j->place).name : "the place";
  switch (j->kind) { case JobKind::Steal: return "Rob " + shop; case JobKind::Kill: return "Kill " + n; case JobKind::Guard: return "Guard " + shop; case JobKind::Find: return "Find who did it, at " + shop; case JobKind::Mend: return "Mend " + n; case JobKind::Curse: return "Curse " + n; case JobKind::Carry: return "Take a parcel to " + n + " in " + c.name(); default: return "Collect a debt from " + n; }
}

std::string Region::jobText(int32_t id) const {
  const Job* j = guilds_->find(id); if (!j) return ""; const Town& c = town(j->town); const std::string where = j->town == player_ ? "" : " in " + c.name(); const auto named = [&](int32_t soul, int t) { const Id i = soul == kPlayerSoul ? town(t).player_ : soul < 0 ? None : town(t).localOf(soul); return i < 0 ? std::string("somebody") : town(t).fullName(i); };
  const std::string who = j->target >= 0 ? named(j->target, j->kind == JobKind::Carry ? j->to : j->town) : "", shop = j->place >= 0 ? c.L(j->place).name : "", client = j->client >= 0 ? named(j->client, j->town) : "";
  std::string why; if (const Id a = j->client >= 0 ? c.localOf(j->client) : None; a >= 0 && (j->kind == JobKind::Kill || j->kind == JobKind::Curse)) { const Id b = c.localOf(j->target); const Memory* worst = nullptr; for (const Memory& m : c.P(a).memories) if (const Event* e = c.findEvent(m.event)) if (b >= 0 && (m.blamed == b || e->a == b) && m.feeling < -0.2f && c.impactOf(e->kind).moral < -0.1f && (!worst || m.feeling < worst->feeling)) worst = &m; why = worst ? " They will only say this much: " + c.describe(*c.findEvent(worst->event), worst->blamed, a) + "." : " Nobody has said why, and you are not to ask."; }
  switch (j->kind) {
    case JobKind::Steal: return "Empty the strongbox at " + shop + where + "." + (client.empty() ? " It is fuller than it should be." : " Somebody wants them to feel it.");
    case JobKind::Kill: return who + where + " is to die. Somebody has paid for it." + why;
    case JobKind::Guard: return client + " wants somebody awake at " + shop + where + " for a night, from dusk until it gets light.";
    case JobKind::Find: { const Case* k = justice_->find(j->ref); const Event* e = k ? c.findEvent(k->event) : nullptr; return client + where + " will pay whoever finds out who did it. " + (e ? c.describe(*e, None) + "." : "") + " The bounty is paid when the court agrees."; }
    case JobKind::Mend: return who + where + " is not getting better on their own, and " + (j->client == j->target ? "has asked for somebody who can mend." : client + " has asked for somebody who can mend.");
    case JobKind::Curse: return "Somebody wants " + who + where + " to have a bad month. It takes a curse." + why;
    case JobKind::Carry: return "Take a sealed parcel from " + client + where + " to " + who + " in " + sites_[ix(j->to)].name + ". You are not to open it.";
    default: return who + where + " owes " + client + " " + coin(j->sum) + ", and has stopped answering the door.";
  }
}

float Region::jobPay(int32_t id) const { const Job* j = guilds_->find(id); if (!j) return 0; const size_t h = static_cast<size_t>(handOf(j->kind)); const int k = guilds_->rank[h]; const float keep = std::floor(j->pay * (k ? kShare : kShare + 0.1f)); return j->pay - keep + (k > 1 ? std::min(guilds_->purse[h] + keep, std::floor(j->pay * 0.15f * static_cast<float>(k - 1))) : 0.0f); }

std::string Region::joinRefusal(Hand h) const {
  if (h >= Hand::Count || player_ < 0) return "There is no such Hand.";
  const Guilds& w = *guilds_; const size_t k = static_cast<size_t>(h); if (w.rank[k]) return "You are one of them already."; if (w.standing[k] < -10) return "\"After what you did? Go away, while you still can.\"";
  const Town& c = town(player_); const auto did = [&](Ev what) { for (const auto& t : towns_) if (t->player_ >= 0) for (const Event& e : t->events_) if (e.kind == what && e.origin < 0 && (e.a == t->player_ || (e.a < 0 && what == Ev::Murdered && static_cast<Id>(e.amount) - 1 == t->player_))) return true; return false; };
  switch (h) {
    case Hand::Black: return did(Ev::Theft) || customs_->knack[static_cast<size_t>(Contest::Dice)] > 25 ? "" : "\"You've never taken anything in your life. It's all over your face. Come back when it isn't.\"";
    case Hand::Red: return did(Ev::Murdered) || w.rank[0] > 1 || w.rank[2] > 1 ? "" : "\"We don't take people who ask,\" they tell you. \"We take people we have heard of. Be trusted by the Black Hand, or the Gray.\"";
    case Hand::Gray: return armed() > 0.1f || wilds_->craft > 8 ? "" : "\"With what?\" they say, and look at your empty hands. \"Come back with something in them.\"";
    case Hand::Blue: { float best = 0; for (float x : magic_->known) best = std::max(best, x); return best >= 10 ? "" : "\"Light the lamp,\" they say. There is a lamp. You look at it together for some time. \"Learn a little magic first.\""; }
    default: return c.playerShop() >= 0 || c.houseOf(c.P(c.player_)).coin >= 300 ? "" : "\"It isn't about the money,\" they say, and it is. Own a business, or have 300 coins.";
  }
}

// ---------------------------------------------------------------- what the player can do

namespace { const char* const kNotHere = "You would have to be in town."; }

DeedResult Region::seekHand(Hand h) {  // an evening of buying drinks for the wrong people
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, kNotHere}; Guilds& w = *guilds_; if (!hiddenHand(h)) return {false, up(handName(h)) + " has its name over the door."}; if (!handPeople(h).empty()) return {false, "You know who to ask already."};
  Town& c = at(player_); const Id inn = c.findPlace(PlaceKind::Tavern, c.P(c.player_).act.place); if (inn < 0) return {false, "There is no tavern here, and no corner to sit in."}; const int hour = static_cast<int>(now_ % kDay) / 60; if (hour < 18 || hour > 22) return {false, "It has to be the evening, when the tavern is full."}; float& purse = c.houseOf(c.P(c.player_)).coin; if (purse < 6) return {false, "You would need 6 coins for drinks."};
  if (c.P(c.player_).act.place != inn) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(inn), ""} : c.goTo(inn); if (!go.ok) return go; } purse -= 6; c.treasury_ += 6; c.advance(110); sync();
  int near = -1, far = 1 << 30; for (const HandMember& m : w.members) if (m.hand == h) { const int t = homeOf(m.soul), d = t < 0 ? -1 : t == player_ ? 0 : minutesBetween(player_, t); if (d >= 0 && d < far) { far = d; near = t; } }
  if (near < 0) return {false, "You ask carefully, and then less carefully. There is nobody left to find."};
  if (near != player_) return {false, "\"Not here,\" somebody says into their cup. \"Try " + town(near).name() + ".\""};
  Broker b(*this); if (!b.rng.chance(clampf(0.4f + w.standing[static_cast<size_t>(h)] * 0.005f + (w.rank[0] ? 0.3f : 0.0f), 0.1f, 0.9f))) return {false, nth({"You buy four drinks and learn a great deal about somebody's knee.", "People stop talking when you sit down, which tells you that you are in the right place.", "\"Never heard of them,\" says a man, a little too quickly. He leaves without finishing his beer."}, b.rng.next())};
  w.found[ix(player_)] = static_cast<uint8_t>(w.found[ix(player_)] | 1u << static_cast<int>(h)); const std::vector<Id> all = handPeople(h); return {true, "On your way out, somebody holds the door for you, and doesn't let go of it. It is " + (all.empty() ? std::string("nobody you know") : c.fullName(all[0])) + ". \"You've been asking,\" they say. \"Ask me.\""};
}

DeedResult Region::joinHand(Id member) {
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, kNotHere}; Town& c = at(player_); if (member < 0 || member >= static_cast<Id>(c.people_.size())) return {false, "They are not here."}; const HandMember* m = guilds_->member(c.P(member).soul); if (!m) return {false, c.P(member).given + " looks at both of their hands, and then at you."}; const Hand h = m->hand;
  const DeedResult near = c.approach(member); if (!near.ok) return near; if (c.asleep(c.P(member))) return {false, c.P(member).given + " is asleep."}; const std::string n = c.P(member).given; if (handPeople(h).empty()) return {false, "\"Who told you that?\" says " + n + ". Nobody did, and now you wish you hadn't asked."};
  c.advance(15); if (const std::string no = joinRefusal(h); !no.empty()) return {false, no}; Guilds& w = *guilds_; w.standing[static_cast<size_t>(h)] = std::max(w.standing[static_cast<size_t>(h)], 5.0f); w.rank[static_cast<size_t>(h)] = 1; Broker(*this).note("You joined " + std::string(handName(h)) + " in " + c.name() + "."); sync();
  static const char* const how[] = {" gives you your own purse back. You hadn't missed it.", " says nothing for a long time, and then writes down your name, and then burns the paper.", " hits you, not very hard, to see what you do. You do the right thing.", " asks you to hold a candle, and watches the flame instead of you.", " shakes your hand, and weighs it."};
  return {true, n + how[static_cast<size_t>(h)] + " You belong to " + handName(h) + " now."};
}

DeedResult Region::leaveHand(Hand h) { if (h >= Hand::Count || !guilds_->rank[static_cast<size_t>(h)]) return {false, "You are not one of them."}; Broker b(*this); for (Job& j : guilds_->jobs) if (j.state == JobState::Taken && j.taker == kPlayerSoul && handOf(j.kind) == h) { j.state = JobState::Open; j.taker = -1; } guilds_->rank[static_cast<size_t>(h)] = 0; b.lean(h, hiddenHand(h) ? -30.0f : -10.0f); return {true, "You tell them you are finished. " + std::string(hiddenHand(h) ? "Nobody argues, and you would rather somebody had." : "They ask for the key back.")}; }

DeedResult Region::takeJob(int32_t id) {
  sync(); const std::vector<int32_t> here = jobsHere(); Guilds& w = *guilds_; int have = 0; for (const Job& j : w.jobs) have += j.state == JobState::Taken && j.taker == kPlayerSoul; Broker b(*this); Job* j = b.job(id); if (!j || j->state != JobState::Open || std::find(here.begin(), here.end(), id) == here.end()) return {false, "That one is gone."}; if (have >= 4) return {false, "You have four things to do already. Do one."};
  j->state = JobState::Taken; j->taker = kPlayerSoul; j->due = std::max(j->due, b.today() + 7); return {true, j->kind == JobKind::Carry ? "The parcel is heavier than it looks. You have until it is missed, which is " + std::to_string(j->due - b.today()) + " days." : "It is yours. You have " + std::to_string(j->due - b.today()) + " days."};
}

DeedResult Region::dropJob(int32_t id) { sync(); Broker b(*this); Job* j = b.job(id); if (!j || j->state != JobState::Taken || j->taker != kPlayerSoul) return {false, "That is not yours to give back."}; j->state = JobState::Open; j->taker = -1; b.lean(handOf(j->kind), -4); return {true, "You give it back. Nobody is angry. It is written down."}; }

std::vector<std::string> Region::jobWays(int32_t id) const {  // what can be tried, in the order workJob() counts them
  const Job* j = guilds_->find(id); if (!j) return {};
  switch (j->kind) { case JobKind::Steal: return {"Go in, and empty the strongbox"}; case JobKind::Kill: return {"At night, while they sleep", "With something in their cup", "With a blade, face to face"}; case JobKind::Guard: return {"Sit up all night"}; case JobKind::Mend: return {"Mend them"}; case JobKind::Curse: return {"Curse them"}; case JobKind::Carry: return {"Hand it over", "Open it, and keep what is inside"}; case JobKind::Collect: return {"Ask politely", "Frighten them", "Pay it for them"}; default: return {}; }
}

std::string Region::jobRefusal(int32_t id, int way) const {
  const Job* j = guilds_->find(id); if (!j || j->state != JobState::Taken || j->taker != kPlayerSoul) return "That is not your contract."; if (way < 0 || way >= static_cast<int>(jobWays(id).size())) return "There is nothing to do but find out who did it."; if (j->kind == JobKind::Carry && way == 1) return "";
  const int there = j->kind == JobKind::Carry ? j->to : j->town; if (player_ != there || outside_ || depths_->inside >= 0) return "That has to be done in " + town(there).name() + "."; const int hour = static_cast<int>(now_ % kDay) / 60, day = static_cast<int>(now_ / kDay); const Town& c = town(there); if (c.P(c.player_).jailUntilDay > c.today()) return "Not from in here.";
  if (j->target >= 0) { const Id i = c.localOf(j->target); if (i < 0 || !c.P(i).alive) return "They are dead."; if (!c.P(i).inTown || c.P(i).household < 0) return "They are not in town."; }
  switch (j->kind) {
    case JobKind::Kill: if (j->tried == day) return "Not twice in one day. They are wide awake now."; if (way == 0 && hour > 4 && hour < 22) return "You would have to wait until after ten at night."; if (way == 1 && (hour < 9 || hour > 21)) return "Nobody is drinking at this hour."; return "";
    case JobKind::Guard: return hour >= 16 || hour < 1 ? "" : "Come back in the evening."; case JobKind::Mend: return castRefusal(School::Mend); case JobKind::Curse: return castRefusal(School::Curse);
    case JobKind::Collect: return way == 2 ? (c.houseOf(c.P(c.player_)).coin < j->sum ? "You don't have that much." : "") : j->tried == day ? "You have asked once today. Let them think about it." : ""; default: return "";
  }
}

DeedResult Region::workJob(int32_t id, int way) {
  sync(); if (const std::string no = jobRefusal(id, way); !no.empty()) return {false, no}; const Job was = *guilds_->find(id); Town& c = at(player_); const Id me = c.player_, them = was.target >= 0 ? c.localOf(was.target) : None; const int32_t day = static_cast<int32_t>(now_ / kDay); const float had = c.houseOf(c.P(me)).coin;
  const auto go = [&](Id at_) { if (c.P(me).act.place == at_) return DeedResult{true, ""}; return c.placed_ ? DeedResult{c.placePlayer(at_), ""} : c.goTo(at_); };
  const auto close = [&](bool well) { sync(); Broker b(*this); Job* j = b.job(id); if (!j || !live(*j)) return std::string(); const float now = c.houseOf(c.P(me)).coin; b.finish(*j, well); return well ? b.paid(*j, now) : std::string(); };
  const auto tried = [&] { for (Job& j : guilds_->jobs) if (j.id == id) { j.tried = day; return static_cast<int>(++j.missed); } return 0; };
  switch (was.kind) {
    case JobKind::Steal: { const DeedResult d = c.deed(Deed::Steal, was.place); if (!d.ok || c.houseOf(c.P(me)).coin <= had + 1) { if (c.nextEvent_ > 0 && d.ok) return {true, d.text + close(false)}; return d; } return {true, d.text + close(true)}; }
    case JobKind::Guard: {
      if (const DeedResult g = go(was.place); !g.ok) return g;
      sync(); const int m = static_cast<int>(now_ % kDay); advance(m > hm(12) ? kDay - m + hm(5) : hm(5) - m); std::string text; { Broker b(*this); for (Job& j : guilds_->jobs) if (live(j) && j.kind == JobKind::Steal && j.town == was.town && j.place == was.place && j.taker != kPlayerSoul) { const Person* p = b.who(j.taker); if (!p) continue; const Id i = p->id; b.caught(was.town, i); b.finish(j, false); b.lean(Hand::Black, -10); harm(player_, me, turned(0.12f)); text = "At three in the morning the back window opens, and a leg comes through it. You take hold of the leg. It belongs to " + c.fullName(i) + ", and the watch are very pleased to meet them."; break; } }
      if (text.empty()) text = nth({"Nothing happens, hour after hour, very slowly. At five a cat walks in, looks at you, and walks out.", "Around two, somebody tries the door, finds that there is a light on, and remembers that they live somewhere else.", "You listen to the building all night. By morning you know every board of it by name."}, mix64(static_cast<uint64_t>(id)));
      return {true, text + close(true)}; }
    case JobKind::Mend: case JobKind::Curse: { if (was.kind == JobKind::Mend && c.P(them).illness < 0.08f && c.P(them).injury < 0.08f) return {true, c.P(them).given + " is up and about already, and thanks you anyway." + close(true)}; const DeedResult d = cast(was.kind == JobKind::Mend ? School::Mend : School::Curse, them); return d.ok ? DeedResult{true, d.text + close(true)} : d; }
    case JobKind::Carry: {
      if (way == 1) { c.houseOf(c.P(me)).coin += was.sum; { Broker b(*this); for (Job& j : guilds_->jobs) if (j.id == id) { b.finish(j, false); b.lean(Hand::Gold, -22); } if (const int t = homeOf(was.client); t >= 0 && town(t).player_ >= 0) { Town& u = at(t); const Id i = u.localOf(was.client); if (i >= 0) { Rel& l = u.rel(i, u.player_); l.trust = clampf(l.trust - 60, -100, 100); l.affection = clampf(l.affection - 35, -100, 100); } } } return {true, "Wax, string, paper, more paper. Inside there are things worth " + coin(was.sum) + ". It was going to be somebody's surprise."}; }
      const DeedResult near = c.approach(them); if (!near.ok) return near; if (c.asleep(c.P(them))) return {false, c.P(them).given + " is asleep. It can wait until morning."}; c.advance(5); return {true, c.P(them).given + " checks the seal, and then looks at you as if you were a better person than you are." + close(true)}; }
    case JobKind::Collect: {
      if (way != 2) { const DeedResult near = c.approach(them); if (!near.ok) return near; if (c.asleep(c.P(them))) return {false, c.P(them).given + " is asleep, and knows it."}; } const std::string n = c.P(them).given; Rel& l = c.rel(them, me);
      if (way == 2) { c.houseOf(c.P(me)).coin -= was.sum; l.affection = clampf(l.affection + 40, -100, 100); l.trust = clampf(l.trust + 35, -100, 100); { Broker b(*this); b.settle(was, them); } return {true, "You put down " + coin(was.sum) + " of your own. When " + n + " hears, they come and find you, and can't get past the first word." + close(true)}; }
      const Person& p = c.P(them); const bool able = c.houseOf(p).coin >= was.sum; float odds = way ? 0.78f - p.trait[Courage] * 0.3f + std::min(0.15f, armed() * 0.1f) : 0.4f + p.trait[Honesty] * 0.3f + clampf(l.trust, -50, 50) * 0.006f; l.affection = clampf(l.affection - (way ? 30.0f : 3.0f), -100, 100); if (way) { l.fear = clampf(l.fear + 35, 0, 100); const int32_t e = c.happen(Ev::Threat, me, them, p.act.place, 0, 1); c.learn(c.P(them), e, me, None, 0, 1); c.witness(e, p.act.place); } c.advance(10);
      bool got = false; { Broker b(*this); got = able && b.rng.chance(odds); if (got) { c.houseOf(c.P(them)).coin -= was.sum; b.settle(was, them); } } if (got) return {true, (way ? n + " counts it out with both hands, and drops some, and counts it again." : n + " goes red, and then goes upstairs, and comes back with all of it. \"I was going to,\" they say.") + close(true)};
      tried(); return {false, !able ? n + " turns out both pockets. There is a button, and a piece of string. They haven't got it." : way ? n + " doesn't move. \"Go on, then,\" they say." : "\"Next week,\" says " + n + ". You both know about next week."}; }
    case JobKind::Kill: {
      if (way == 0) { const Id home = c.houseOf(c.P(them)).home; if (home >= 0 && c.P(them).act.place != home) return {false, c.P(them).given + " is not at home tonight."}; if (const DeedResult g = go(home >= 0 ? home : c.P(them).act.place); !g.ok) return g; } else if (const DeedResult near = c.approach(them); !near.ok) return near;
      if (way == 0 && !c.asleep(c.P(them))) return {false, "There is a light under the door. " + c.P(them).given + " is still awake."};
      const std::string n = c.P(them).given; int eyes = 0; for (Id i : c.L(c.P(them).act.place).occupants) eyes += i != me && i != them && c.awakeHere(c.P(i), c.P(them).act.place);
      const int inner = guilds_->rank[static_cast<size_t>(Hand::Red)]; const float e = static_cast<float>(eyes), odds = clampf((way == 0 ? 0.6f + armed() * 0.15f : way == 1 ? 0.5f + magic_->known[static_cast<size_t>(School::Grow)] * 0.003f : 0.5f + armed() * 0.3f - c.P(them).trait[Courage] * 0.1f) + static_cast<float>(inner) * 0.06f - static_cast<float>(was.missed) * 0.15f, 0.05f, 0.95f), sees = clampf(way == 0 ? 0.12f + e * 0.2f : way == 1 ? 0.06f + e * 0.015f : 0.25f + e * 0.25f, 0, 0.97f);
      bool done = false, out = false; { Broker b(*this); done = b.rng.chance(odds); out = b.rng.chance(sees); if (done) b.kill(player_, me, them, out); else b.escape(player_, me, them, way != 1 || out, way == 1 ? 0.15f : 0.25f); } if (!done && way == 2) harm(player_, me, turned(0.28f)); c.advance(20);
      if (done) return {true, (way == 0 ? n + " never wakes up. You stand there for longer than you meant to." : way == 1 ? n + " drinks it, and makes a face, and finishes it out of politeness. It takes until the evening." : "It is quick, and it is not like the songs. " + n + " looks surprised, and then doesn't look like anything.") + (out ? " Somebody saw you." : " Nobody saw.") + close(true)};
      Rel& l = c.rel(them, me); if (way != 1 || out) { l.affection = -100; l.trust = -100; } const bool over = tried() > 1; return {false, (way == 0 ? n + " opens their eyes. Then everybody in the street is awake." : way == 1 ? n + " smells it, puts it down, and looks slowly round the room." : n + " is better at this than you were told. You get away, and not all of your blood does.") + (over ? " There won't be a third chance. " + up(handName(Hand::Red)) + " will send somebody else." + close(false) : "")}; }
    default: return {false, "There is nothing to do but find out who did it."};
  }
}

void Region::callOff(int32_t id) { Broker b(*this); if (Job* j = b.job(id); j && live(*j)) { j->taker = -1; b.finish(*j, false); } }

DeedResult Region::warnOf(int32_t id) {  // tell whoever it is aimed at
  sync(); const Job* k = guilds_->find(id); if (!k || !live(*k) || (k->kind != JobKind::Kill && k->kind != JobKind::Steal && k->kind != JobKind::Curse) || k->target == kPlayerSoul) return {false, "There is nobody to warn."}; if (player_ != k->town || outside_ || depths_->inside >= 0) return {false, kNotHere}; const std::vector<int32_t> here = jobsHere(); if (std::find(here.begin(), here.end(), id) == here.end()) return {false, "There is nobody to warn."};
  Town& c = at(player_); const Id bid = k->place >= 0 ? c.L(k->place).business : None, them = k->target >= 0 ? c.localOf(k->target) : bid >= 0 ? c.B(bid).owner : None; if (them < 0 || c.P(them).household < 0) return {false, "There is nobody to warn."}; const DeedResult near = c.approach(them); if (!near.ok) return near; if (c.asleep(c.P(them))) return {false, c.P(them).given + " is asleep."}; c.advance(10); sync();
  Broker b(*this); Job* j = b.job(id); if (!j || !live(*j)) return {false, "You are too late."}; const Hand h = handOf(j->kind); const bool mine = j->taker == kPlayerSoul, dire = j->kind == JobKind::Kill; j->taker = -1; b.finish(*j, false); if (mine) b.lean(h, -12); Person& p = c.P(them); Rel& l = c.rel(them, c.player_); l.affection = clampf(l.affection + (dire ? 55.0f : 20.0f), -100, 100); l.trust = clampf(l.trust + (dire ? 55.0f : 22.0f), -100, 100); const float gift = std::floor(std::min(c.houseOf(p).coin * 0.15f, dire ? 60.0f : 15.0f)); c.houseOf(p).coin -= gift; c.houseOf(c.P(c.player_)).coin += gift;
  const bool known = b.rng.chance(mine ? 0.7f : 0.45f); if (known) { b.lean(h, dire ? -50.0f : -30.0f); b.note(up(handName(h)) + " knows who warned " + p.given + "."); }
  return {true, (dire ? p.given + " sits down. After a while they ask you to say it again. \"Who?\" they say, and then, \"No. Don't tell me.\"" : p.given + " thanks you, and goes to look at the locks.") + (gift >= 1 ? " They press " + coin(gift) + " into your hand." : "") + (known ? " On your way home, somebody is walking behind you, and wants you to hear it." : "")};
}

DeedResult Region::turnIn(Id member) {  // to the watch
  sync(); if (player_ < 0 || outside_ || depths_->inside >= 0) return {false, kNotHere}; Town& c = at(player_); if (member < 0 || member >= static_cast<Id>(c.people_.size())) return {false, "They are not here."}; const HandMember* m = guilds_->member(c.P(member).soul); if (!m || !hiddenHand(m->hand) || handPeople(m->hand).empty()) return {false, "The guard asks you what they are supposed to have done. You don't know."};
  if (!Broker::free(c, c.P(member))) return {false, "They are out of the watch's reach."};
  const Hand h = m->hand; const Id post = c.meetingPlace(PlaceKind::Watch); if (c.P(c.player_).act.place != post) { const DeedResult go = c.placed_ ? DeedResult{c.placePlayer(post), ""} : c.goTo(post); if (!go.ok) return go; } c.advance(20); sync(); const std::string n = c.fullName(member);
  if (!Broker::free(c, c.P(member))) return {false, "They are out of the watch's reach."};
  const int own = powers_->pocket[ix(player_)]; Broker b(*this); b.lean(h, -55); if (own >= 0 && powers_->list[ix(own)].kind == PowerKind::Outlaw) { b.note(up(handName(h)) + " heard that you went to the watch. The watch told them."); return {false, "The guard writes nothing down. \"I'll see that the right people hear about it,\" they say, and you understand, a little late, who the right people are."}; }
  b.caught(player_, member); c.P(member).jailUntilDay = b.today() + 30; const int32_t soul = c.P(member).soul; for (Job& j : guilds_->jobs) if (j.state == JobState::Taken && j.taker == soul) { j.state = JobState::Open; j.taker = -1; } guilds_->members.erase(std::remove_if(guilds_->members.begin(), guilds_->members.end(), [&](const HandMember& x) { return x.soul == soul; }), guilds_->members.end());
  const float pay = std::floor(std::min(40.0f, std::max(0.0f, c.treasury_))); c.treasury_ -= pay; c.houseOf(c.P(c.player_)).coin += pay; for (Id i : c.houseOf(c.P(member)).members) if (i != c.player_) { Rel& l = c.rel(i, c.player_); l.affection = clampf(l.affection - 50, -100, 100); l.trust = clampf(l.trust - 50, -100, 100); } Rel& l = c.rel(member, c.player_); l.affection = -90; l.trust = -100;
  const size_t left = handPeople(h).size(); b.note("You gave " + n + " to the watch."); return {true, "They take four guards, and they are back within the hour with " + n + ". You are paid " + coin(pay) + ". " + (left ? "There " + std::string(left == 1 ? "is one more" : "are " + std::to_string(left) + " more") + " of them in " + c.name() + ", and they all know your name now." : up(handName(h)) + " has nobody left in " + c.name() + ". For now.")};
}

// ---------------------------------------------------------------- talk

std::string Town::handTalk(const Person& p, bool trusted) const {
  const int a = age(p); if (!guilds_) return "The Five Hands? Not out here. We do our own stealing."; const uint64_t s = mix64(static_cast<uint64_t>(p.soul) * 617u + static_cast<uint64_t>(today() / 2));
  if (a < 13) return s % 2 ? "There are five Hands, and I can say them all. Black, red, gray, blue and gold. Gold is the boring one." : "If you leave your window open, the Black Hand takes your toys. That's why I sleep on mine.";
  const HandMember* m = guilds_->member(p.soul); const bool in = m && guilds_->rank[static_cast<size_t>(m->hand)], known = m && (trusted || in || (guilds_->found[static_cast<size_t>(index_)] >> static_cast<int>(m->hand) & 1));
  if (m && (!hiddenHand(m->hand) || known)) {
    int open = 0; for (const Job& j : guilds_->jobs) open += j.state == JobState::Open && j.town == index_ && handOf(j.kind) == m->hand && j.target != kPlayerSoul; const std::string work = open ? open == 1 ? "There's one contract going." : "There are " + std::to_string(open) + " contracts going." : "There's nothing going just now.";
    switch (m->hand) {
      case Hand::Black: return in ? work + " Don't run afterwards. People look at people who run." : "You know what I am, then. Good. Then you know I've already counted your purse.";
      case Hand::Red: return in ? work + " Eat something first. I mean it." : "Keep your voice where it is. Nobody's paid me for you. I'd have said hello differently.";
      case Hand::Gray: return work + " Gray Hand. We stand where we're paid to stand. It's honest, in a way."; case Hand::Blue: return work + " The Blue Hand looks after anybody who can do a little, and sells it by the hour."; default: return work + " The Gold Hand never lost a parcel. We've lost people. Never a parcel.";
    }
  }
  if (m) return "The Hands? I wouldn't know anything about that. Why? Who said I would?";
  bool bounty = false; for (const Job& j : guilds_->jobs) bounty = bounty || (j.client == p.soul && live(j) && !hiddenHand(handOf(j.kind)) && j.kind != JobKind::Curse); if (bounty) return "I've put up money with them. Ask them about it. I've had enough of waiting for things to sort themselves out.";
  for (size_t e = events_.size(); e-- > 0 && now_ - events_[e].t < 20 * kDay;) if (events_[e].kind == Ev::Attempted && events_[e].origin < 0 && events_[e].b != p.id) return "You heard about " + (events_[e].b == player_ ? std::string("that business with you") : fullName(events_[e].b)) + "? Somebody paid for that. You don't get the Red Hand for nothing.";
  return nth({"Black steals, Red kills, Gray fights, Blue casts and Gold sells. My mother taught me that before my letters.", "If you want the gray, the blue or the gold, just ask. If you want the other two, sit in the tavern and buy drinks. I've never done it. I've heard.", "People say the Hands run everything. I've met some of them. They couldn't run a bath.", "I pay the Gold Hand to carry it, the Gray Hand to guard it, and I suppose the Black Hand gets it in the end.", "The little gangs pay the Black Hand so they're allowed to be little gangs. That's what I was told."}, s);
}

bool Region::handsSound() const {
  const Guilds& w = *guilds_; if (w.found.size() != towns_.size() || w.members.size() > 20000 || w.jobs.size() > 20000 || w.notes.size() > 200 || w.next < 1 || w.next > 1000000000) return false; const auto day = [](int32_t d) { return d > -100000000 && d < 100000000; }; const auto ok = [](float v, float lo, float hi) { return v >= lo && v <= hi; };
  const auto soul = [&](int32_t s, int t) { if (s < 0) return s == -1; if (s == kPlayerSoul) return player_ >= 0; if (s >> 20 >= size() || (s & 0xfffff) >= static_cast<int32_t>(town(s >> 20).people_.size())) return false; if (t < 0) return true; const Id i = town(t).localOf(s); return i >= None && i < static_cast<Id>(town(t).people_.size()); };
  for (int h = 0; h < kHands; ++h) if (!ok(w.purse[h], 0, 1e9f) || !ok(w.standing[h], -100, 100) || w.rank[h] > 3 || w.done[h] < 0 || w.done[h] > 1000000000 || w.mine[h] < 0 || w.mine[h] > 1000000000) return false;
  if (!day(w.lastKilling) || w.killed < 0 || w.killed > 1000000000 || w.foiled < 0 || w.foiled > 1000000000) return false;
  for (const HandNote& n : w.notes) if (!day(n.day)) return false;
  for (const HandMember& m : w.members) if (m.soul < 0 || m.soul == kPlayerSoul || !soul(m.soul, -1) || m.hand >= Hand::Count || m.rank < 1 || m.rank > 3 || !day(m.since) || m.done < 0 || m.done > 1000000000) return false;
  for (const Job& j : w.jobs) { if (!day(j.posted) || !day(j.due) || !day(j.tried) || j.id < 1 || j.id >= w.next || j.kind >= JobKind::Count || j.state > JobState::Failed || j.town < 0 || j.town >= size() || j.to < -1 || j.to >= size() || (j.kind == JobKind::Carry && j.to < 0) || !soul(j.client, j.town) || !soul(j.taker, -1) || !soul(j.target, j.to >= 0 ? j.to : j.town) || !ok(j.pay, 0, 1e6f) || !ok(j.sum, 0, 1e6f) || j.place < None || j.place >= static_cast<Id>(town(j.town).places_.size())) return false;
    const bool person = j.kind != JobKind::Steal && j.kind != JobKind::Guard && j.kind != JobKind::Find; if ((person && j.target < 0) || (!person && j.place < 0 && j.kind != JobKind::Find) || (j.target == kPlayerSoul && j.kind != JobKind::Kill) || (j.state == JobState::Taken && j.taker < 0)) return false; }
  return true;
}

}  // namespace hz
