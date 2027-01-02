// Saving and loading. One serialize() describes the whole state, so the save,
// the load and the fingerprint can never disagree about what matters.
#include "horizon/region.h"
#include <cstring>
#include <type_traits>

namespace hz {
namespace {
constexpr uint32_t kMagic = 0x315a4f48, kVersion = 28, kOldest = 25;  // older ones, back to kOldest, still load

struct Writer { std::vector<uint8_t>& out; static constexpr bool reading = false; void raw(const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); } };
struct Hasher { uint64_t h = 1469598103934665603ULL; static constexpr bool reading = false; void raw(const void* p, size_t n) { const uint8_t* b = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ULL; } };
struct Reader { const std::vector<uint8_t>& in; size_t at = 0; bool ok = true; uint32_t version = kVersion; static constexpr bool reading = true;
  void raw(void* p, size_t n) { if (!ok || n > in.size() - at) { ok = false; std::memset(p, 0, n); return; } std::memcpy(p, in.data() + at, n); at += n; } };

template <class A, class T> void io(A& ar, T& v);
template <class A, class... T> void all(A& ar, T&... v) { (io(ar, v), ...); }

template <class A> void fields(A& ar, Rel& r) { all(ar, r.other, r.affection, r.trust, r.respect, r.fear, r.attraction, r.familiarity, r.debt, r.lastMetDay); }
template <class A> void fields(A& ar, Event& e) { all(ar, e.id, e.kind, e.t, e.a, e.b, e.place, e.amount, e.closed, e.weight, e.origin, e.originId, e.tale, e.power); }
template <class A> void fields(A& ar, Memory& m) { all(ar, m.event, m.blamed, m.from, m.day, m.strength, m.feeling, m.retellings, m.firsthand, m.toldPlayer); }
template <class A> void fields(A& ar, Activity& a) { all(ar, a.kind, a.why, a.place, a.who, a.good, a.item); }
template <class A> void fields(A& ar, DiaryEntry& d) { all(ar, d.t, d.act); }
template <class A> void fields(A& ar, LifeNote& l) { all(ar, l.event); }
template <class A> void fields(A& ar, Room& r) { all(ar, r.kind, r.floor, r.x, r.y, r.w, r.h); }
template <class A> void fields(A& ar, Door& d) { all(ar, d.floor, d.x, d.y, d.a, d.b); }
template <class A> void fields(A& ar, Stair& s) { all(ar, s.lowerFloor, s.x, s.y, s.lower, s.upper); }
template <class A> void fields(A& ar, Furn& f) { all(ar, f.kind, f.room, f.x, f.y, f.w, f.h); }
template <class A> void fields(A& ar, Gathering& g) { all(ar, g.kind, g.place, g.start, g.end, g.a, g.b, g.held, g.power, g.ref); }
template <class A> void fields(A& ar, Weather& w) { all(ar, w.temperature, w.rain, w.wind, w.cloud, w.snow, w.dryness); }
template <class A> void fields(A& ar, Place& p) { all(ar, p.id, p.kind, p.name, p.tx, p.ty, p.tw, p.th, p.doorX, p.doorY, p.facing, p.floors, p.cellar, p.outdoor, p.built, p.damage, p.fire, p.business, p.household, p.yours, p.grade, p.burns, p.rooms, p.doors, p.stairs, p.furniture, p.occupants); }
template <class A> void fields(A& ar, Household& h) { all(ar, h.id, h.home, h.guest, h.members, h.coin, h.pantry, h.clothesWear, h.toolWear, h.furnitureWear); }
template <class A> void fields(A& ar, Business& b) { all(ar, b.id, b.kind, b.place, b.workplace, b.name, b.owner, b.staff, b.slots, b.coin, b.wage, b.stock, b.soldToday, b.incomeAvg, b.hoursToday, b.open, b.civic, b.closedDay, b.troubledWeeks); }
template <class A> void fields(A& ar, Person& p) {
  all(ar, p.id, p.given, p.family, p.born, p.female, p.alive, p.inTown, p.player, p.soul, p.visitor, p.away, p.livesIn, p.errand, p.host, p.lodging, p.house, p.forebear, p.faction, p.rank, p.birthDay, p.deathDay, p.mother, p.father, p.partner, p.bond, p.bondDay, p.children, p.household, p.trait, p.likesWomen, p.likesMen, p.hair, p.build, p.hobby, p.dream, p.dreamDay, p.skill);
  all(ar, p.food, p.rest, p.social, p.joy, p.faith, p.god, p.folk, p.crown, p.elven, p.concord, p.mood, p.health, p.illness, p.injury, p.pregnantUntil, p.unbornFather, p.business, p.shiftStart, p.shiftEnd, p.jobDay, p.joblessDays, p.unhappyDays, p.homelessDays, p.earnedToday, p.jailUntilDay, p.wantedFor);
  all(ar, p.act, p.from, p.departT, p.arriveT, p.endT, p.settledT, p.lastWorshipDay, p.lastShopDay, p.lastTavernDay, p.rels, p.memories, p.diary, p.life);
}
template <class A> void fields(A& ar, TownMap& m) { all(ar, m.w, m.h, m.tiles); }

template <class A> void fields(A& ar, RegionMap& m) { all(ar, m.n, m.land, m.height, m.flow); }
template <class A> void fields(A& ar, Site& s) { all(ar, s.name, s.kind, s.living, s.x, s.y); }
template <class A> void fields(A& ar, Road& r) { all(ar, r.a, r.b, r.cells, r.km, r.effort, r.closedUntil); }
template <class A> void fields(A& ar, Lot& l) { all(ar, l.town, l.business, l.good, l.qty); }
template <class A> void fields(A& ar, Journey& j) { all(ar, j.id, j.errand, j.stage, j.from, j.to, j.via, j.party, j.there, j.host, j.departT, j.arriveT, j.leaveT, j.cargo, j.robbed, j.met, j.hurt); }
template <class A> void fields(A& ar, Tie& t) { all(ar, t.a, t.b); }

template <class A> void fields(A& ar, Figure& f) { all(ar, f.id, f.given, f.house, f.female, f.born, f.died, f.mother, f.father, f.spouse, f.home, f.heart, f.epithet, f.ruledFrom, f.ruledTo); }
template <class A> void fields(A& ar, House& h) { all(ar, h.name, h.seat, h.since, h.gone, h.founder, h.standing, h.ruled); }
template <class A> void fields(A& ar, OldPlace& p) { all(ar, p.name, p.kind, p.living, p.x, p.y, p.founded, p.lost, p.hero, p.square); }
template <class A> void fields(A& ar, Past& e) { all(ar, e.id, e.kind, e.year, e.place, e.who, e.foe, e.house, e.rival, e.mark, e.cause, e.number, e.shade, e.weight, e.text, e.town, e.soul); }
template <class A> void fields(A& ar, Mark& m) { all(ar, m.kind, m.name, m.x, m.y, m.event); }
template <class A> void fields(A& ar, History& h) { all(ar, h.from, h.to, h.region, h.places, h.houses, h.figures, h.events, h.marks, h.roads, h.grudges); }

template <class A> void fields(A& ar, Power& p) { all(ar, p.kind, p.name, p.standing, p.house, p.mark, p.seat, p.since, p.lead, p.coin, p.heat, p.members, p.fellDay, p.last, p.hold, p.stance); }
template <class A> void fields(A& ar, Scheme& s) { all(ar, s.id, s.plot, s.by, s.town, s.foe, s.agent, s.target, s.place, s.due, s.ordered, s.betrayed); }
template <class A> void fields(A& ar, Racket& r) { all(ar, r.by, r.town, r.business); }
template <class A> void fields(A& ar, Deedlog& d) { all(ar, d.day, d.by, d.town, d.foe, d.weight, d.open, d.text); }
template <class A> void fields(A& ar, Task& t) { all(ar, t.kind, t.town, t.soul, t.place, t.given, t.due); }
template <class A> void fields(A& ar, Powers& p) { all(ar, p.list, p.schemes, p.rackets, p.log, p.ruler, p.pocket, p.pocketed, p.crown, p.lord, p.crownDay, p.nextScheme, p.lastFire, p.lastKilling, p.dice, p.mine, p.rank, p.favour, p.regard, p.task, p.seen); }

template <class A> void fields(A& ar, Band& b) { all(ar, b.id, b.kind, b.act, b.x, b.y, b.px, b.py, b.denX, b.denY, b.goX, b.goY, b.count, b.fed, b.harm, b.foe, b.kills, b.legend); }
template <class A> void fields(A& ar, Hunt& h) { all(ar, h.id, h.town, h.band, h.party, h.x, h.y, h.departT, h.thereT, h.homeT, h.back, h.paid, h.meat, h.slain); }
template <class A> void fields(A& ar, Bounty& b) { all(ar, b.town, b.band, b.coin, b.day); }
template <class A> void fields(A& ar, Report& r) { all(ar, r.town, r.band, r.code, r.x, r.y, r.day); }
template <class A> void fields(A& ar, Lost& l) { all(ar, l.town, l.who, l.code, l.due); }
template <class A> void fields(A& ar, Wilds& w) { all(ar, w.bands, w.hunts, w.bounties, w.reports, w.lost, w.legends, w.grass, w.dread, w.next, w.dice, w.craft, w.facing, w.bound, w.eaten, w.taken, w.killed); }

template <class A> void fields(A& ar, Hall& h) { all(ar, h.kind, h.level, h.gx, h.gy, h.look, h.x, h.y, h.w, h.h, h.trap, h.trapSeen, h.sprung, h.seen, h.been, h.searched); }
template <class A> void fields(A& ar, Gap& g) { all(ar, g.a, g.b, g.kind, g.shut); }
template <class A> void fields(A& ar, Relic& r) { all(ar, r.kind, r.hall, r.hidden, r.read, r.held, r.worth, r.figure, r.house, r.look); }
template <class A> void fields(A& ar, Haunt& h) { all(ar, h.kind, h.hall, h.count, h.figure, h.seen, h.gone); }
template <class A> void fields(A& ar, Delve& d) { all(ar, d.halls, d.gaps, d.relics, d.haunts, d.visits, d.lastDay); }
template <class A> void fields(A& ar, Venture& v) { all(ar, v.id, v.town, v.delve, v.party, v.departT, v.thereT, v.homeT, v.back, v.result, v.coin); }
template <class A> void fields(A& ar, Missing& m) { all(ar, m.town, m.delve, m.hall, m.who, m.since, m.until, m.dead, m.found); }
template <class A> void fields(A& ar, Depths& d) { all(ar, d.delves, d.ventures, d.missing, d.next, d.dice, d.inside, d.at, d.was, d.party, d.light, d.haunt, d.band, d.since, d.slain, d.rested, d.nerve, d.found, d.perished, d.rescued); }

template <class A> void fields(A& ar, Mage& g) { all(ar, g.soul, g.school, g.renown, g.power, g.strain, g.since, g.wonders, g.harms, g.reach, g.taughtBy); }
template <class A> void fields(A& ar, Haunting& h) { all(ar, h.id, h.town, h.who, h.place, h.by, h.since, h.known); }
template <class A> void fields(A& ar, Hex& h) { all(ar, h.town, h.who, h.by, h.until); }
template <class A> void fields(A& ar, Dread& d) { all(ar, d.town, d.soul, d.heat); }
template <class A> void fields(A& ar, Charge& c) { all(ar, c.town, c.soul, c.accuser, c.due); }
template <class A> void fields(A& ar, Exile& e) { all(ar, e.town, e.soul, e.mark, e.since, e.until); }
template <class A> void fields(A& ar, Warding& x) { all(ar, x.town, x.place, x.until, x.power); }
template <class A> void fields(A& ar, Spell& x) { all(ar, x.name, x.a, x.b, x.skill, x.cast); }
template <class A> void fields(A& ar, Clue& k) { all(ar, k.kind, k.value, k.found, k.watch); }
template <class A> void fields(A& ar, Statement& k) { all(ar, k.who, k.named, k.saw); }
template <class A> void fields(A& ar, Case& c) { all(ar, c.id, c.event, c.town, c.kind, c.culprit, c.victim, c.suspect, c.place, c.stage, c.verdict, c.sentence, c.when, c.opened, c.trial, c.closed, c.until, c.clues, c.said, c.word, c.spoken, c.accuser, c.wrong, c.account); }
template <class A> void fields(A& ar, Win& v) { all(ar, v.day, v.town, v.what, v.soul, v.field, v.name); }
template <class A> void fields(A& ar, Oath& o) { all(ar, o.a, o.b, o.day); }
template <class A> void fields(A& ar, HandMember& m) { all(ar, m.soul, m.hand, m.rank, m.since, m.done); }
template <class A> void fields(A& ar, Job& j) { all(ar, j.id, j.kind, j.state, j.town, j.to, j.client, j.target, j.taker, j.place, j.ref, j.pay, j.sum, j.posted, j.due, j.tried, j.missed); }
template <class A> void fields(A& ar, HandNote& n) { all(ar, n.day, n.text); }
template <class A> void fields(A& ar, Animal& a) { all(ar, a.id, a.kind, a.name, a.female, a.coat, a.bold, a.warm, a.born, a.owner, a.town, a.trust, a.fed, a.skill, a.grudge, a.hurt, a.drawn, a.waits, a.since, a.careDay, a.cared, a.with); }
template <class A> void fields(A& ar, Wooing& q) { all(ar, q.band, q.trust, q.day); }
template <class A> void fields(A& ar, Animals& k) { all(ar, k.list, k.wooed, k.next, k.riding, k.hatches, k.news, k.newsDay, k.dice); }
template <class A> void fields(A& ar, Guilds& g) { all(ar, g.members, g.jobs, g.notes, g.next, g.lastKilling, g.purse, g.done, g.killed, g.foiled, g.standing, g.rank, g.mine, g.found, g.dice); }
template <class A> void fields(A& ar, Outing& o) { all(ar, o.id, o.town, o.who, o.other, o.place, o.kind, o.state, o.when, o.asked); }
template <class A> void fields(A& ar, Confidence& q) { all(ar, q.town, q.soul, q.kind, q.ref, q.day, q.due, q.state, q.text); }
template <class A> void fields(A& ar, Hoped& h) { all(ar, h.soul, h.dream, h.day, h.letter, h.name); }
template <class A> void fields(A& ar, NearNote& n) { all(ar, n.day, n.text); }
template <class A> void fields(A& ar, Nearness& w) { all(ar, w.outings, w.told, w.hoped, w.notes, w.next, w.dice); }
template <class A> void fields(A& ar, Loss& l) { all(ar, l.soul, l.about, l.day, l.kind, l.given); }
template <class A> void fields(A& ar, Stranger& s) { all(ar, s.soul, s.day, s.met); }
template <class A> void fields(A& ar, SpireAsk& a) { all(ar, a.soul, a.day); }
template <class A> void fields(A& ar, SpireNote& n) { all(ar, n.day, n.text); }
template <class A> void fields(A& ar, Vigil& v) { all(ar, v.stage, v.end, v.dark, v.known, v.relit, v.climbed, v.met, v.shown, v.opening, v.closing, v.heard, v.losses, v.strangers, v.friend_, v.about, v.offered, v.gave, v.gone, v.willing, v.asked, v.notes, v.dice); }
template <class A> void fields(A& ar, OmenNote& n) { all(ar, n.day, n.text); }
template <class A> void fields(A& ar, Omen& w) { all(ar, w.state, w.doom, w.soul, w.ref, w.seen, w.due, w.ended, w.tried, w.walked, w.known, w.shown, w.opening, w.met, w.turned, w.fell, w.notes, w.dice); }
template <class A> void fields(A& ar, Customs& c) { all(ar, c.wins, c.kin, c.knack, c.entered, c.won, c.shown, c.heard, c.dice); }
template <class A> void fields(A& ar, Justice& j) { all(ar, j.list, j.seen, j.next, j.tried, j.guilty, j.wronged, j.righted, j.solved, j.dice); }
template <class A> void fields(A& ar, Magic& m) { all(ar, m.mana, m.wards, m.spells, m.shining, m.shine, m.mages, m.haunts, m.hexes, m.dread, m.charges, m.exiles, m.temper, m.fear, m.seen, m.next, m.dice, m.known, m.strain, m.blessed, m.lesson, m.wonders, m.laid, m.banished, m.cleared); }

template <class A> void fields(A& ar, Hearth& h) { all(ar, h.bought, h.hopes, h.regular, h.rentDue, h.missed, h.shiftDay, h.shifts, h.lastWorked, h.byHand, h.eveningDay, h.teachDay, h.adoptDay); }
template <class A> void fields(A& ar, Forebear& f) { all(ar, f.soul, f.name, f.heir, f.born, f.ended, f.town, f.died); }
template <class A> void fields(A& ar, Landmark& l) { all(ar, l.id, l.kind, l.name, l.x, l.y, l.year, l.house, l.figure, l.event, l.ruined, l.reach, l.town, l.look, l.seen); }
template <class A> void fields(A& ar, Sights& s) { all(ar, s.list); }
template <class A> void fields(A& ar, Part& p) { all(ar, p.stuff, p.share); }
template <class A> void fields(A& ar, Thing& t) { all(ar, t.id, t.form, t.parts, t.count, t.size, t.cooked, t.burnt, t.dry, t.work, t.edge, t.temper, t.polish, t.fired, t.made, t.kept, t.tint, t.hafted, t.strung, t.leather, t.charm, t.charmed, t.name, t.how); }
template <class A> void fields(A& ar, Kept& k) { all(ar, k.soul, k.what, k.day, k.liked); }
template <class A> void fields(A& ar, Discovery& d) { all(ar, d.name, d.how, d.times); }
template <class A> void fields(A& ar, Sale& s) { all(ar, s.town, s.business, s.day, s.full); }
template <class A> void fields(A& ar, Craft& c) { all(ar, c.things, c.next, c.dice, c.wield, c.wear, c.forage, c.book, c.kept, c.picked, c.sales, c.praised); }
template <class A> void fields(A& ar, Plan& p) { all(ar, p.ground, p.upper, p.cellar, p.walls, p.roof); }
template <class A> void fields(A& ar, Dwelling& h) { all(ar, h.town, h.place, h.plan, h.have, h.work, h.craft, h.hands, h.done, h.begun, h.finished, h.shiftDay, h.shifts, h.shown, h.diary); }
template <class A> void fields(A& ar, Homestead& h) { all(ar, h.houses, h.dice, h.changes); }
template <class A> void fields(A& ar, Asked& a) { all(ar, a.soul, a.day); }
template <class A> void fields(A& ar, Colony& c) { all(ar, c.town, c.begun, c.stage, c.led, c.tax, c.open, c.pot, c.word, c.plenty, c.project, c.hours, c.done, c.chosen, c.hired, c.hungry, c.shiftDay, c.shifts, c.asked, c.diary); }
template <class A> void fields(A& ar, Realm& w) { all(ar, w.list, w.dice, w.changes); }
template <class A> void fields(A& ar, Soldier& s) { all(ar, s.soul, s.town, s.who, s.banner, s.since); }
template <class A> void fields(A& ar, Word& s) { all(ar, s.day, s.town, s.text); }
template <class A> void fields(A& ar, Host& h) { all(ar, h.side, h.doing, h.her, h.captain, h.men, h.hurt, h.cheer, h.bread, h.guns, h.at, h.to, h.since, h.departT, h.arriveT, h.regard, h.gentle); }
template <class A> void fields(A& ar, Hold& q) { all(ar, q.banner, q.by, q.shut, q.since, q.walls, q.nerve, q.dead, q.sway); }
template <class A> void fields(A& ar, Clash& c) { all(ar, c.town, c.storm, c.side, c.at, c.edge); }
template <class A> void fields(A& ar, Campaign& w) { all(ar, w.hosts, w.holds, w.clashes, w.next, w.fought, w.taken, w.stormed, w.sieges, w.lifted, w.folk, w.raised, w.last.day, w.last.town, w.last.won, w.last.dead, w.last.folk, w.last.storm, w.dice, w.sworn, w.rank, w.missed, w.battles, w.saved, w.part, w.partSide, w.done); }
template <class A> void fields(A& ar, Strife& w) { all(ar, w.reign, w.ending, w.heir, w.queen, w.heat, w.arms, w.since, w.nextBattle, w.battles, w.pew, w.gone, w.words, w.dead, w.home, w.levied, w.regard, w.spoke, w.dice); }
template <class A> void fields(A& ar, Life& l) { all(ar, l.origin, l.began, l.tie, l.where, l.opening, l.odd, l.dying, l.chosen, l.line, l.dice); }

template <class T> struct IsList : std::false_type {};
template <class T> struct IsList<std::vector<T>> : std::true_type {};
template <class T> struct IsList<std::deque<T>> : std::true_type {};

template <class A, class T> void io(A& ar, T& v) {
  if constexpr (std::is_same_v<T, bool>) { uint8_t b = v ? 1 : 0; ar.raw(&b, 1); if constexpr (A::reading) v = b != 0; }
  else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) ar.raw(&v, sizeof v);
  else if constexpr (std::is_array_v<T>) { for (auto& e : v) io(ar, e); }
  else if constexpr (std::is_same_v<T, std::string> || IsList<T>::value) {
    uint32_t n = static_cast<uint32_t>(v.size()); io(ar, n);
    if constexpr (A::reading) { if (!ar.ok || n > ar.in.size() - ar.at) { ar.ok = false; return; } if constexpr (IsList<T>::value) v = T(n); else v.assign(n, '\0'); }
    for (auto& e : v) io(ar, e);
  } else fields(ar, v);
}
}  // namespace

template <class A> void Town::serialize(A& ar) {
  all(ar, name_, seed_, aging_, inRegion_, placed_, pace_, kind_, living_, index_, scale_, siteNames_, leaving_, crown_, missed_, rng_.s, now_, map_, people_, places_, households_, businesses_, events_, nextEvent_, gatherings_, weather_);
  all(ar, price_, sold_, demand_, treasury_, taxRate_, harvest_, mayor_, player_, feverUntil_, fires_, births_, deaths_, weddings_, arrivals_, departures_, thefts_, wakeRing_, view_, hearth_, founder_, pot_, raising_, laid_);
}

// Every save ends with a check number over all that came before, so a damaged file is refused, not played.
static uint64_t checkNumber(const std::vector<uint8_t>& b, size_t n) { uint64_t h = 14695981039346656037ULL; for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ULL; return h; }
static void seal(std::vector<uint8_t>& b) { const uint64_t h = checkNumber(b, b.size()); for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(h >> (8 * i))); }
static bool whole(const std::vector<uint8_t>& b) { if (b.size() < 16) return false; uint64_t h = 0; for (size_t i = 0; i < 8; ++i) h |= static_cast<uint64_t>(b[b.size() - 8 + i]) << (8 * i); return h == checkNumber(b, b.size() - 8); }

std::vector<uint8_t> Town::save() const {
  std::vector<uint8_t> out; Writer w{out}; uint32_t m = kMagic, v = kVersion; io(w, m); io(w, v);
  const_cast<Town*>(this)->serialize(w);  // a Writer only reads
  seal(out);
  return out;
}

uint64_t Town::hash() const { Hasher h; const_cast<Town*>(this)->serialize(h); return h.h; }

bool Town::load(const std::vector<uint8_t>& bytes) {
  if (!whole(bytes)) return false;
  Reader r{bytes}; uint32_t m = 0, v = 0; io(r, m); io(r, v);
  if (!r.ok || m != kMagic || v < kOldest || v > kVersion) return false;
  Town t; t.serialize(r);
  if (!r.ok || r.at + 8 != bytes.size() || t.wakeRing_.size() != static_cast<size_t>(kDay) || !(t.pace_ >= 4 && t.pace_ <= 200)) return false;
  t.buildRoutes(); t.indexEvents();
  for (const Person& p : t.people_) if (p.soul >> 20 != t.index_) t.souls_[p.soul] = p.id;
  *this = std::move(t);
  return true;
}

// A region is its own state followed by a complete save of every town.
template <class A> void Region::serialize(A& ar) {
  all(ar, name_, rng_.s, now_, map_, sites_, roads_, journeys_, nextJourney_, ties_, flow_, player_, outside_, cell_.x, cell_.y, wary_, trophies_, mauled_);
  uint32_t n = static_cast<uint32_t>(moved_.size()); io(ar, n);
  if constexpr (A::reading) { if (!ar.ok || n > ar.in.size() - ar.at) { ar.ok = false; return; } moved_.resize(n); }
  for (Moved& m : moved_) all(ar, m.soul, m.town);
  if constexpr (A::reading) { history_ = std::make_unique<History>(); powers_ = std::make_unique<Powers>(); wilds_ = std::make_unique<Wilds>(); depths_ = std::make_unique<Depths>(); magic_ = std::make_unique<Magic>(); life_ = std::make_unique<Life>(); sights_ = std::make_unique<Sights>(); craft_ = std::make_unique<Craft>(); homestead_ = std::make_unique<Homestead>(); realm_ = std::make_unique<Realm>(); strife_ = std::make_unique<Strife>(); justice_ = std::make_unique<Justice>(); customs_ = std::make_unique<Customs>(); guilds_ = std::make_unique<Guilds>(); kept_ = std::make_unique<Animals>(); war_ = std::make_unique<Campaign>(); near_ = std::make_unique<Nearness>(); vigil_ = std::make_unique<Vigil>(); omen_ = std::make_unique<Omen>(); }
  if (history_ && powers_ && wilds_ && depths_ && magic_ && life_ && sights_ && craft_ && homestead_ && realm_ && strife_ && justice_ && customs_ && guilds_ && kept_ && war_ && near_) all(ar, *history_, chronicled_, *powers_, *wilds_, *depths_, *magic_, *life_, *sights_, *craft_, *homestead_, *realm_, *strife_, *justice_, *customs_, *guilds_, *kept_, *war_, *near_, *vigil_);
  if constexpr (A::reading) { if (ar.version < 26) return; }  // black dogs came with 26
  if (omen_) all(ar, *omen_);
  if constexpr (A::reading) { if (ar.version < 27) return; }  // and getting up again with 27
  if (life_) all(ar, life_->returns, life_->how, life_->back, life_->backDay, life_->word);
  if constexpr (A::reading) { if (ar.version < 28) return; }  // and people who come along with 28
  if (depths_) all(ar, depths_->company, depths_->companyTown, depths_->companyDay, depths_->together, depths_->delved);
}

std::vector<uint8_t> Region::save() const {
  std::vector<uint8_t> out; Writer w{out}; uint32_t m = kMagic + 1, v = kVersion, n = static_cast<uint32_t>(towns_.size()); io(w, m); io(w, v); io(w, n);
  const_cast<Region*>(this)->serialize(w);
  for (const auto& t : towns_) { std::vector<uint8_t> b = t->save(); io(w, b); }
  seal(out);
  return out;
}

uint64_t Region::hash() const { Hasher h; const_cast<Region*>(this)->serialize(h); for (const auto& t : towns_) { uint64_t x = t->hash(); io(h, x); } return h.h; }

bool Region::load(const std::vector<uint8_t>& bytes) {
  if (!whole(bytes)) return false;
  Reader r{bytes}; uint32_t m = 0, v = 0, n = 0; io(r, m); io(r, v); io(r, n);
  if (!r.ok || m != kMagic + 1 || v < kOldest || v > kVersion || n == 0 || n > 200) return false;
  r.version = v;
  Region t; t.serialize(r); if (!r.ok || t.sites_.size() != n || t.flow_.size() != static_cast<size_t>(n) * n * static_cast<size_t>(kGoods) || t.map_.land.size() != static_cast<size_t>(t.map_.n) * static_cast<size_t>(t.map_.n) || t.player_ >= static_cast<int>(n)) return false;
  for (uint32_t i = 0; i < n; ++i) { std::vector<uint8_t> b; io(r, b); t.towns_.push_back(std::make_unique<Town>()); if (!r.ok || !t.towns_.back()->load(b)) return false; }
  if (r.at + 8 != bytes.size() || !t.historySound() || !t.powersSound() || !t.wildsSound() || !t.depthsSound() || !t.magicSound() || !t.lifeSound() || !t.sightsSound() || !t.craftSound() || !t.housesSound() || !t.realmSound() || !t.strifeSound() || !t.justiceSound() || !t.customsSound() || !t.handsSound() || !t.keptSound() || !t.warSound() || !t.nearSound() || !t.vigilSound() || !t.omenSound()) return false;
  for (size_t i = 0; i < t.towns_.size(); ++i) { Town& w = *t.towns_[i]; w.past_ = t.history_.get(); w.powers_ = t.powers_.get(); w.wilds_ = t.wilds_.get(); w.depths_ = t.depths_.get(); w.magic_ = t.magic_.get(); w.life_ = t.life_.get(); w.sights_ = t.sights_.get(); w.craft_ = t.craft_.get(); w.strife_ = t.strife_.get(); w.justice_ = t.justice_.get(); w.customs_ = t.customs_.get(); w.guilds_ = t.guilds_.get(); w.kept_ = t.kept_.get(); w.war_ = t.war_.get(); w.near_ = t.near_.get(); w.vigil_ = t.vigil_.get(); w.omen_ = t.omen_.get(); w.homeCell_ = {static_cast<float>(t.sites_[i].x) + 0.5f, static_cast<float>(t.sites_[i].y) + 0.5f}; }
  *this = std::move(t); return true;
}

}  // namespace hz
