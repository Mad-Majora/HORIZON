// A thin JSON layer over Town, for the browser viewer. The simulation itself is untouched.
#include "horizon/town.h"
#include <algorithm>
#include <memory>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif
using namespace hz;
namespace {
std::unique_ptr<Town> T; std::string out; std::vector<float> pos; std::vector<uint8_t> blob;
std::string q(const std::string& s) { std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += c; } else if (static_cast<unsigned char>(c) < 32) r += ' '; else r += c; } return r + "\""; }
std::string n(float v) { if (!std::isfinite(v)) v = 0; int64_t x = static_cast<int64_t>(v * 100 + (v < 0 ? -0.5f : 0.5f)); std::string s = x < 0 ? "-" : ""; if (x < 0) x = -x; return s + std::to_string(x / 100) + "." + (x % 100 < 10 ? "0" : "") + std::to_string(x % 100); }
std::string n(int v) { return std::to_string(v); }
const char* done(std::string s) { out = std::move(s); return out.c_str(); }
struct Obj { std::string s = "{"; Obj& raw(const char* k, const std::string& v) { if (s.size() > 1) s += ","; s += "\""; s += k; s += "\":"; s += v; return *this; } Obj& str(const char* k, const std::string& v) { return raw(k, q(v)); } template <class V> Obj& num(const char* k, V v) { return raw(k, n(v)); } std::string end() { return s + "}"; } };
struct Arr { std::string s = "["; void add(const std::string& v) { if (s.size() > 1) s += ","; s += v; } std::string end() { return s + "]"; } };
std::string when(Minute t) { Date d = dateOf(t); return std::string(seasonName(d.season)) + " " + std::to_string(d.dayOfSeason + 1) + ", " + std::to_string(d.year); }
bool okP(int i) { return T && i >= 0 && i < static_cast<int>(T->people().size()); }
bool okL(int i) { return T && i >= 0 && i < static_cast<int>(T->places().size()); }
std::string result(const DeedResult& r) { return Obj().num("ok", r.ok ? 1 : 0).str("text", r.text).end(); }
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE void hz_new(double seed, int aging) { TownConfig c; c.seed = static_cast<uint64_t>(seed); c.aging = aging != 0; T = std::make_unique<Town>(c); T->addPlayer("Traveller", ""); /* let some life happen, then open on a dry market day */ T->advance(37 * kDay + hm(9, 30)); for (int i = 0; i < 40 && (dateOf(T->now()).weekday != kMarketDay || T->weather().rain > 0); ++i) T->advance(kDay); }
EMSCRIPTEN_KEEPALIVE void hz_name(const char* g, const char* f) { T->renamePlayer(g, f); }
EMSCRIPTEN_KEEPALIVE void hz_advance(int m) { T->advance(m); }
EMSCRIPTEN_KEEPALIVE const char* hz_map() {
  const TownMap& m = T->map(); std::string tiles; for (Tile t : m.tiles) tiles += static_cast<char>('a' + static_cast<int>(t));
  Arr ps; for (const Place& p : T->places()) {
    Arr rooms, furn, doors, stairs;
    for (const Room& r : p.rooms) rooms.add("[" + n(int(r.kind)) + "," + n(int(r.floor)) + "," + n(r.x) + "," + n(r.y) + "," + n(r.w) + "," + n(r.h) + "," + q(roomKindName(r.kind)) + "]");
    for (const Furn& f : p.furniture) furn.add("[" + n(int(f.kind)) + "," + n(int(p.rooms[static_cast<size_t>(f.room)].floor)) + "," + n(f.x) + "," + n(f.y) + "," + n(f.w) + "," + n(f.h) + "]");
    for (const Door& d : p.doors) doors.add("[" + n(int(d.floor)) + "," + n(d.x) + "," + n(d.y) + "," + n(int(d.b)) + "]");
    for (const Stair& s : p.stairs) stairs.add("[" + n(int(s.lowerFloor)) + "," + n(s.x) + "," + n(s.y) + "]");
    ps.add(Obj().num("id", p.id).num("k", int(p.kind)).num("x", p.tx).num("y", p.ty).num("w", p.tw).num("h", p.th).num("f", int(p.facing)).num("fl", int(p.floors)).num("c", p.cellar ? 1 : 0).num("o", p.outdoor ? 1 : 0).num("dx", p.doorX).num("dy", p.doorY).raw("rooms", rooms.end()).raw("furn", furn.end()).raw("doors", doors.end()).raw("stairs", stairs.end()).end());
  }
  return done(Obj().num("w", m.w).num("h", m.h).str("tiles", tiles).raw("places", ps.end()).end());
}
// id, x, y, floor, flags (1 walking, 2 indoors, 4 asleep, 8 player), act, place, look
EMSCRIPTEN_KEEPALIVE float* hz_positions(double t) {
  pos.clear(); pos.push_back(0);
  for (const Person& p : T->people()) { if (!p.alive || !p.inTown || p.act.place < 0) continue; PersonView v = T->view(p.id, t); int fl = (v.walking ? 1 : 0) | (v.indoors ? 2 : 0) | (!v.walking && (p.act.kind == Act::Sleep || p.act.kind == Act::RestSick) ? 4 : 0) | (p.player ? 8 : 0);
    int age = T->age(p); int look = p.hair + (age < 14 ? 10 : age > 62 ? 20 : 0) + (p.female ? 100 : 0);
    for (float f : {static_cast<float>(p.id), v.pos.x, v.pos.y, static_cast<float>(v.floor), static_cast<float>(fl), static_cast<float>(p.act.kind), static_cast<float>(p.act.place), static_cast<float>(look)}) pos.push_back(f); }
  pos[0] = static_cast<float>((pos.size() - 1) / 8); return pos.data();
}
EMSCRIPTEN_KEEPALIVE const char* hz_head() {
  Date d = dateOf(T->now()); TownStats s = T->stats(); const Weather& w = T->weather(); Arr st;  // building states
  for (const Place& p : T->places()) if (!p.built || p.damage > 0.01f || p.fire > 0) st.add("[" + n(p.id) + "," + n(p.built ? 1 : 0) + "," + n(p.damage) + "," + n(p.fire) + "]");
  const Person& me = T->people()[static_cast<size_t>(T->player())];
  return done(Obj().str("town", T->name()).num("min", d.minute).num("day", d.dayOfSeason + 1).str("season", seasonName(d.season)).num("si", int(d.season)).num("year", d.year).str("weekday", weekdayName(d.weekday)).num("pop", s.population).num("kids", s.children).num("jobs", s.employed).num("idle", s.jobless).num("sick", s.sick).num("jail", s.jailed).num("homeless", s.homeless)
    .num("births", s.births).num("deaths", s.deaths).num("weddings", s.weddings).num("thefts", s.thefts).num("arrivals", s.arrivals).num("left", s.departures).num("mood", s.avgMood).num("food", s.foodDays).num("bread", T->price(Good::Bread)).num("grain", T->price(Good::Grain)).num("temp", w.temperature).num("rain", w.rain).num("snow", w.snow ? 1 : 0).num("cloud", w.cloud)
    .num("mayor", T->mayor()).str("mayorName", T->mayor() >= 0 ? T->fullName(T->mayor()) : "").num("me", T->player()).str("meName", me.given + (me.family.empty() ? "" : " " + me.family)).num("mePlace", me.act.place).str("meAt", T->activityText(me)).str("meJob", T->jobTitle(me)).num("coin", T->households()[static_cast<size_t>(me.household)].coin).raw("st", st.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_people() { Arr a; for (const Person& p : T->people()) if (p.alive && p.inTown && !p.player) a.add("[" + n(p.id) + "," + q(T->fullName(p.id)) + "," + n(T->age(p)) + "," + q(T->jobTitle(p)) + "]"); return done(a.end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_person(int id) {
  if (!okP(id)) return done("null"); const Person& p = T->people()[static_cast<size_t>(id)]; const Household& h = T->households()[static_cast<size_t>(p.household)]; Id me = T->player();
  Arr rel, mem, day, life; std::vector<const Rel*> rs; for (const Rel& r : p.rels) if (r.other != me) rs.push_back(&r);
  auto kin = [&](const Rel& r) { const Person& o = T->people()[static_cast<size_t>(r.other)]; return p.partner == r.other || p.mother == r.other || p.father == r.other || o.mother == id || o.father == id; };
  std::sort(rs.begin(), rs.end(), [&](const Rel* a, const Rel* b) { float x = std::fabs(a->affection) + (kin(*a) ? 300.0f : 0.0f), y = std::fabs(b->affection) + (kin(*b) ? 300.0f : 0.0f); return x != y ? x > y : a->other < b->other; });
  int k = 0; for (const Rel* r : rs) { const Person& o = T->people()[static_cast<size_t>(r->other)]; if (!o.inTown || k++ >= 14) continue; rel.add("[" + n(r->other) + "," + q(T->fullName(r->other)) + "," + q(T->relationText(id, r->other) + (o.alive ? "" : ", dead")) + "," + n(r->affection) + "," + n(r->trust) + "]"); }
  std::vector<const Memory*> ms; for (const Memory& m : p.memories) ms.push_back(&m); std::sort(ms.begin(), ms.end(), [](const Memory* a, const Memory* b) { return a->event > b->event; });
  k = 0; for (const Memory* m : ms) { const Event* e = T->findEvent(m->event); if (!e || k++ >= 14) continue; mem.add("[" + q(T->describe(*e, m->blamed)) + "," + q(m->firsthand ? "" : m->from >= 0 ? T->people()[static_cast<size_t>(m->from)].given : "someone") + "," + n(int(m->retellings)) + "," + n(m->feeling) + "," + n(T->today() - m->day) + "," + n(m->blamed >= 0 && e->a >= 0 && m->blamed != e->a ? 1 : 0) + "]"); }
  for (size_t i = p.diary.size() > 16 ? p.diary.size() - 16 : 0; i < p.diary.size(); ++i) day.add("[" + q(clockText(static_cast<int>(p.diary[i].t % kDay))) + "," + q(T->activityLine(p.diary[i].act, p)) + "," + n(static_cast<int>(T->today() - p.diary[i].t / kDay)) + "]");
  for (const LifeNote& l : p.life) if (const Event* e = T->findEvent(l.event)) life.add("[" + q(when(e->t)) + "," + q(T->describe(*e)) + "]");
  const Rel* mine = T->findRel(id, me); std::string home = h.home >= 0 ? "" : "nowhere";
  return done(Obj().num("id", id).str("name", T->fullName(id)).str("born", p.born != p.family ? p.born : "").num("age", T->age(p)).num("alive", p.alive ? 1 : 0).num("here", p.inTown ? 1 : 0).num("fem", p.female ? 1 : 0).num("hair", int(p.hair)).num("build", int(p.build)).str("job", T->jobTitle(p)).num("biz", p.business >= 0 ? T->businesses()[static_cast<size_t>(p.business)].place : -1).num("boss", p.business >= 0 && T->businesses()[static_cast<size_t>(p.business)].owner == id ? 1 : 0).num("home", h.home).num("place", p.act.place).num("act", int(p.act.kind))
    .str("now", T->activityText(p)).str("why", T->reasonText(p)).str("traits", T->personality(p)).str("mood", T->moodText(p)).num("moodv", p.mood).str("hobby", hobbyName(p.hobby)).num("food", p.food).num("rest", p.rest).num("social", p.social).num("joy", p.joy).num("faith", p.faith).num("coin", h.coin).num("ill", p.illness)
    .str("toYou", mine ? T->relationText(id, me) : "stranger").num("aff", mine ? mine->affection : 0.0f).num("trust", mine ? mine->trust : 0.0f).num("fear", mine ? mine->fear : 0.0f).raw("rel", rel.end()).raw("mem", mem.end()).raw("day", day.end()).raw("life", life.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_place(int id) {
  if (!okL(id)) return done("null"); const Place& p = T->places()[static_cast<size_t>(id)]; Arr occ, res, staff, stock; std::string name = p.name, note;
  auto pr = [&](Id i, const std::string& x) { return "[" + n(i) + "," + q(T->fullName(i)) + "," + q(x) + "]"; };
  for (Id i : p.occupants) { const Person& o = T->people()[static_cast<size_t>(i)]; if (o.arriveT <= T->now() && !o.player) occ.add(pr(i, T->activityText(o))); }
  if (p.kind == PlaceKind::House) { name = !p.built ? "Empty plot" : "Empty house"; if (p.household >= 0) { const Household& h = T->households()[static_cast<size_t>(p.household)]; if (!h.members.empty()) name = "The " + T->people()[static_cast<size_t>(h.members[0])].family + " house"; for (Id i : h.members) res.add(pr(i, std::to_string(T->age(T->people()[static_cast<size_t>(i)])) + ", " + T->jobTitle(T->people()[static_cast<size_t>(i)]))); } }
  Obj o; int own = -1;
  if (p.business >= 0) { const Business& b = T->businesses()[static_cast<size_t>(p.business)]; own = b.owner; for (Id i : b.staff) staff.add(pr(i, T->jobTitle(T->people()[static_cast<size_t>(i)]))); for (int g = 0; g < kGoods; ++g) if (b.stock[g] >= 1) stock.add("[" + q(goodInfo(static_cast<Good>(g)).name) + "," + n(int(b.stock[g])) + "," + n(T->price(static_cast<Good>(g))) + "]"); o.num("civic", b.civic ? 1 : 0); if (!b.open) note = "Closed. Nobody is running it."; else if (!b.civic) note = b.coin < 60 ? "Struggling to pay its people." : b.coin > 550 ? "Doing well." : "Getting by."; }
  if (p.fire > 0) note = "On fire."; else if (p.damage >= 0.5f) note = "Too badly burned to use."; else if (p.damage > 0.05f) note = "Damaged by fire, under repair."; if (!p.built) note = "Nobody has built here yet. The town builds when homes run short.";
  return done(o.num("id", id).str("name", name).str("kind", placeKindName(p.kind)).num("biz", p.business >= 0 ? 1 : 0).num("owner", own).str("note", note).num("out", p.outdoor ? 1 : 0).num("built", p.built ? 1 : 0).raw("occ", occ.end()).raw("res", res.end()).raw("staff", staff.end()).raw("stock", stock.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_news(int max) {
  Arr a; const auto& ev = T->events(); int k = 0; for (size_t i = ev.size(); i-- > 0 && k < max;) { const Event& e = ev[i]; bool mine = e.a == T->player() || e.b == T->player(); if (e.weight < 1 && !mine) continue; ++k; const bool secret = e.kind == Ev::Theft && !e.closed && !mine;  /* an unsolved theft stays unsolved */ a.add("[" + n(int(e.id)) + "," + q(when(e.t)) + "," + q(secret ? T->describe(e, None) : T->describe(e)) + "," + n(secret ? -1 : e.a >= 0 ? e.a : e.b) + "," + n(e.place) + "," + n(int(e.weight)) + "," + n(int(e.kind)) + "]"); }
  return done(a.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_talk(int id, int topic, int about) { if (!okP(id)) return done("\"\""); return done(q(T->talk(id, static_cast<Topic>(clampi(topic, 0, 9)), about))); }
EMSCRIPTEN_KEEPALIVE const char* hz_deed(int d, int target, int about, int amount) { return done(result(T->deed(static_cast<Deed>(clampi(d, 0, 12)), target, about, amount))); }
EMSCRIPTEN_KEEPALIVE const char* hz_goto(int place) { return done(result(T->goTo(place))); }
EMSCRIPTEN_KEEPALIVE void hz_fate(int k, int place) { if (k == 0) T->igniteBuilding(place); else if (k == 1) T->failHarvest(); else T->startFever(); }
EMSCRIPTEN_KEEPALIVE uint8_t* hz_save() { blob = T->save(); return blob.data(); }
EMSCRIPTEN_KEEPALIVE int hz_save_size() { return static_cast<int>(blob.size()); }
EMSCRIPTEN_KEEPALIVE uint8_t* hz_load_buf(int size) { blob.assign(static_cast<size_t>(std::max(0, size)), 0); return blob.data(); }
EMSCRIPTEN_KEEPALIVE int hz_load() { auto t = std::make_unique<Town>(); if (!t->load(blob) || t->player() < 0) return 0; T = std::move(t); return 1; }
EMSCRIPTEN_KEEPALIVE double hz_now() { return static_cast<double>(T->now()); }
EMSCRIPTEN_KEEPALIVE const char* hz_about_me() {
  Id me = T->player(); int good = 0, bad = 0, known = 0; for (const Person& p : T->people()) if (p.alive && p.inTown && !p.player) if (const Rel* r = T->findRel(p.id, me)) { ++known; good += r->affection > 8; bad += r->affection < -8; }
  Arr ev; int k = 0; const auto& all = T->events(); for (size_t i = all.size(); i-- > 0 && k < 12;) { const Event& e = all[i]; if (e.a != me && e.b != me && e.kind != Ev::Rumour) continue; int knows = 0, heard = 0; for (const Person& p : T->people()) if (!p.player && p.alive && p.inTown) for (const Memory& m : p.memories) if (m.event == e.id) { ++knows; heard += !m.firsthand; } if (!knows) continue; ++k; ev.add("[" + q(e.kind == Ev::Rumour ? "The rumour: " + T->describe(e) : T->describe(e)) + "," + n(knows) + "," + n(heard) + "]"); }
  return done(Obj().num("n", known).num("good", good).num("bad", bad).raw("ev", ev.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_hash() { return done(q(std::to_string(T->hash()))); }
}
