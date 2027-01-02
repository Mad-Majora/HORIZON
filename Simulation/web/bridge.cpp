// A thin JSON layer over Region and Town, for the browser viewer. The simulation itself is untouched.
#include "horizon/region.h"
#include <algorithm>
#include <memory>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif
using namespace hz;
namespace {
std::unique_ptr<Region> R; Town* T = nullptr; int view = 0; /* the settlement on screen */ std::string out; std::vector<float> pos; std::vector<uint8_t> blob;
std::string q(const std::string& s) { std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += c; } else if (c == '\n') r += "\\n"; else if (static_cast<unsigned char>(c) < 32) r += ' '; else r += c; } return r + "\""; }
std::string n(float v) { if (!std::isfinite(v)) v = 0; int64_t x = static_cast<int64_t>(v * 100 + (v < 0 ? -0.5f : 0.5f)); std::string s = x < 0 ? "-" : ""; if (x < 0) x = -x; return s + std::to_string(x / 100) + "." + (x % 100 < 10 ? "0" : "") + std::to_string(x % 100); }
std::string n(int v) { return std::to_string(v); }
const char* done(std::string s) { out = std::move(s); return out.c_str(); }
struct Obj { std::string s = "{"; Obj& raw(const char* k, const std::string& v) { if (s.size() > 1) s += ","; s += "\""; s += k; s += "\":"; s += v; return *this; } Obj& str(const char* k, const std::string& v) { return raw(k, q(v)); } template <class V> Obj& num(const char* k, V v) { return raw(k, n(v)); } std::string end() { return s + "}"; } };
struct Arr { std::string s = "["; void add(const std::string& v) { if (s.size() > 1) s += ","; s += v; } std::string end() { return s + "]"; } };
std::string when(Minute t) { Date d = dateOf(t); return std::string(seasonName(d.season)) + " " + std::to_string(d.dayOfSeason + 1) + ", " + std::to_string(d.year); }
bool okP(int i) { return T && i >= 0 && i < static_cast<int>(T->people().size()); }
bool okL(int i) { return T && i >= 0 && i < static_cast<int>(T->places().size()); }
std::string result(const DeedResult& r) { return Obj().num("ok", r.ok ? 1 : 0).str("text", r.text).end(); }
Town& home() { return R->at(R->playerTown()); }  // where the player is
struct Spot { int town = -1; Id id = None; bool away = false; };
Spot locate(int32_t soul) {  // where someone is now, or where they set out from
  Spot s; for (int i = 0; i < R->size(); ++i) for (const Person& p : R->town(i).people()) if (p.soul == soul && p.alive) { if (p.inTown) return {i, p.id, false}; if (p.away) s = {i, p.id, true}; }
  return s;
}
const Journey* journeyOf(int town, Id id) { for (const Journey& j : R->journeys()) if (j.from == town) for (Id p : j.party) if (p == id) return &j; return nullptr; }
std::string siteOf(int i) { return R->sites()[static_cast<size_t>(i)].name; }
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE void hz_new(double seed, int aging) { RegionConfig c; c.seed = static_cast<uint64_t>(seed); c.aging = aging != 0; T = nullptr; R = std::make_unique<Region>(c); view = 0; T = &R->at(0); }
// Everything there is to choose from before a life begins, and then the life.
EMSCRIPTEN_KEEPALIVE const char* hz_starts() {
  Arr o, t, k; for (int i = 0; i < static_cast<int>(Origin::Count); ++i) o.add("[" + q(originName(static_cast<Origin>(i))) + "," + q(originText(static_cast<Origin>(i))) + "]");
  for (int i = 0; i < R->size(); ++i) { const Town& c = R->town(i); int empty = 0; for (const Place& p : c.places()) empty += p.kind == PlaceKind::House && p.usable() && p.household < 0 && !p.yours; t.add("[" + q(c.name()) + "," + n(static_cast<int>(c.kind())) + "," + n(empty) + "," + n(c.stats().population) + "]"); }
  for (int i = 0; i < kBizKinds; ++i) k.add(q(placeKindName(static_cast<PlaceKind>(i))));
  return done("{\"o\":" + o.end() + ",\"t\":" + t.end() + ",\"k\":" + k.end() + "}");
}
EMSCRIPTEN_KEEPALIVE const char* hz_begin(int really, int origin, int folk, int female, int loves, int age, int town, int trade, const char* given, const char* family) {
  Start s; s.origin = static_cast<Origin>(clampi(origin, 0, static_cast<int>(Origin::Count) - 1)); s.folk = static_cast<Folk>(clampi(folk, 0, static_cast<int>(Folk::Count) - 1)); s.female = female != 0; s.loves = loves != 0; s.age = clampi(age, 0, 200); s.town = static_cast<int16_t>(clampi(town, 0, R->size() - 1)); s.trade = static_cast<BizKind>(trade < 0 ? static_cast<int>(BizKind::Count) : clampi(trade, 0, kBizKinds - 1)); s.given = given; s.family = family;
  if (!really) return done(q(R->beginRefusal(s)));
  const DeedResult r = R->begin(s); if (r.ok) { view = R->playerTown(); T = &R->at(view); } return done("{\"ok\":" + std::string(r.ok ? "1" : "0") + ",\"t\":" + q(r.text) + ",\"odd\":" + q(R->life().odd) + "}");
}
EMSCRIPTEN_KEEPALIVE const char* hz_began() { const Life& l = R->life(); return done("[" + n(l.origin < Origin::Count ? static_cast<int>(l.origin) : -1) + "," + q(originName(l.origin)) + "," + q(l.opening) + "," + q(l.odd) + "]"); }
EMSCRIPTEN_KEEPALIVE int hz_dry_market() { return dateOf(T->now()).weekday == kMarketDay && T->weather().rain <= 0; }
EMSCRIPTEN_KEEPALIVE void hz_view(int i) { view = clampi(i, 0, R->size() - 1); T = &R->at(view); }
EMSCRIPTEN_KEEPALIVE int hz_viewing() { return view; }
EMSCRIPTEN_KEEPALIVE void hz_name(const char* g, const char* f) { R->renamePlayer(g, f); }
EMSCRIPTEN_KEEPALIVE void hz_advance(int m) { R->advance(m); }
static int roofOf(Id place) { const int i = R->houseAt(view, place); return i < 0 ? -1 : static_cast<int>(matterOf(R->homestead().houses[static_cast<size_t>(i)].plan.roof).colour); }
EMSCRIPTEN_KEEPALIVE const char* hz_map() {
  const TownMap& m = T->map(); std::string tiles; const int own = R->colonyOf(view);
  const auto has = [&](PlaceKind k) { for (const Place& p : T->places()) if (p.kind == k && p.built) return true; return false; };
  const bool young = own >= 0, farm = has(PlaceKind::Farm), herd = has(PlaceKind::Pasture); const int stage = young ? R->realm().list[static_cast<size_t>(own)].stage : 2;
  std::vector<uint8_t> lane; if (young) {  // lanes and yards come with the buildings beside them
    lane.assign(m.tiles.size(), 0); const auto mark = [&](const Place& p, int r, uint8_t v) { for (int y = std::max(0, p.ty - r); y < std::min(m.h, p.ty + p.th + r); ++y) for (int x = std::max(0, p.tx - r); x < std::min(m.w, p.tx + p.tw + r); ++x) lane[static_cast<size_t>(y * m.w + x)] |= v; };
    for (const Place& p : T->places()) if (p.built && !p.outdoor) { mark(p, 7, 1); mark(p, 2, 2); }
  }
  size_t at = 0;
  for (Tile t : m.tiles) {  // the map is laid out from the first day, but nothing is ploughed or paved until somebody has done it
    if (young && ((t == Tile::Crop && !farm) || (t == Tile::Pasture && !herd) || (t == Tile::Grave && stage < 1) || (t == Tile::Road && !(lane[at] & 1)) || ((t == Tile::Yard || t == Tile::Building) && !(lane[at] & 2)))) t = Tile::Grass;
    if (young && t == Tile::Paving && stage < 2) t = stage < 1 ? Tile::Grass : Tile::Road;
    ++at; tiles += static_cast<char>('a' + static_cast<int>(t));
  }
  Arr ps; for (const Place& p : T->places()) {
    Arr rooms, furn, doors, stairs;
    for (const Room& r : p.rooms) rooms.add("[" + n(int(r.kind)) + "," + n(int(r.floor)) + "," + n(r.x) + "," + n(r.y) + "," + n(r.w) + "," + n(r.h) + "," + q(roomKindName(r.kind)) + "]");
    for (const Furn& f : p.furniture) furn.add("[" + n(int(f.kind)) + "," + n(int(p.rooms[static_cast<size_t>(f.room)].floor)) + "," + n(f.x) + "," + n(f.y) + "," + n(f.w) + "," + n(f.h) + "]");
    for (const Door& d : p.doors) doors.add("[" + n(int(d.floor)) + "," + n(d.x) + "," + n(d.y) + "," + n(int(d.b)) + "]");
    for (const Stair& s : p.stairs) stairs.add("[" + n(int(s.lowerFloor)) + "," + n(s.x) + "," + n(s.y) + "]");
    ps.add(Obj().num("id", p.id).str("n", p.name).num("k", int(p.kind)).num("x", p.tx).num("y", p.ty).num("w", p.tw).num("h", p.th).num("f", int(p.facing)).num("fl", int(p.floors)).num("c", p.cellar ? 1 : 0).num("o", p.outdoor ? 1 : 0).num("dx", p.doorX).num("dy", p.doorY).num("rc", roofOf(p.id)).raw("rooms", rooms.end()).raw("furn", furn.end()).raw("doors", doors.end()).raw("stairs", stairs.end()).end());
  }
  return done(Obj().num("w", m.w).num("h", m.h).str("tiles", tiles).raw("places", ps.end()).end());
}
// id, x, y, floor, flags (1 walking, 2 indoors, 4 asleep, 8 player), act, place, look
EMSCRIPTEN_KEEPALIVE float* hz_positions(double t) {
  pos.clear(); pos.push_back(0);
  for (const Person& p : T->people()) { if (!p.alive || !p.inTown || p.act.place < 0) continue; PersonView v = T->view(p.id, t); int fl = (v.walking ? 1 : 0) | (v.indoors ? 2 : 0) | (!v.walking && (p.act.kind == Act::Sleep || p.act.kind == Act::RestSick) ? 4 : 0) | (p.player ? 8 : 0);
    int age = T->age(p); int look = p.hair + (age < 14 ? 10 : age > 62 ? 20 : 0) + (p.female ? 100 : 0) + static_cast<int>(p.folk) * 1000;
    for (float f : {static_cast<float>(p.id), v.pos.x, v.pos.y, static_cast<float>(v.floor), static_cast<float>(fl), static_cast<float>(p.act.kind), static_cast<float>(p.act.place), static_cast<float>(look)}) pos.push_back(f); }
  pos[0] = static_cast<float>((pos.size() - 1) / 8); return pos.data();
}
static std::string rising() { Arr a; const auto& l = R->homestead().houses; for (size_t i = 0; i < l.size(); ++i) if (!l[i].done && l[i].town == view) a.add("[" + n(l[i].place) + "," + n(l[i].work / std::max(1.0f, R->houseHours(static_cast<int>(i)))) + "," + n(static_cast<int>(matterOf(l[i].plan.walls).colour)) + "," + n(static_cast<int>(R->houseStage(static_cast<int>(i)))) + "]");
  const int own = R->colonyOf(view); if (own >= 0) { const Colony& w = R->realm().list[static_cast<size_t>(own)]; if (w.project >= 0) { const float f = std::min(1.0f, (w.done + T->laid()) / std::max(1.0f, w.hours)); a.add("[" + n(w.project) + "," + n(f) + "," + n(0xc9a368) + "," + n(f < 0.5f ? 0 : f < 0.85f ? 1 : 2) + "]"); } }
  return a.end();
}
EMSCRIPTEN_KEEPALIVE const char* hz_head() {
  Date d = dateOf(T->now()); TownStats s = T->stats(); const Weather& w = T->weather(); Arr st;  // building states
  for (const Place& p : T->places()) if (!p.built || p.damage > 0.01f || p.fire > 0) st.add("[" + n(p.id) + "," + n(p.built ? 1 : 0) + "," + n(p.damage) + "," + n(p.fire) + "]");
  const Person& me = home().people()[static_cast<size_t>(home().player())];
  return done(Obj().str("town", T->name()).num("view", view).num("mt", R->playerTown()).str("mtName", home().name()).num("site", int(T->kind())).num("far", view == R->playerTown() ? 0 : R->travelMinutes(view)).num("visitors", s.visitors).num("away", s.away).num("min", d.minute).num("day", d.dayOfSeason + 1).str("season", seasonName(d.season)).num("si", int(d.season)).num("year", d.year).str("weekday", weekdayName(d.weekday)).num("pop", s.population).num("kids", s.children).num("jobs", s.employed).num("idle", s.jobless).num("sick", s.sick).num("jail", s.jailed).num("homeless", s.homeless)
    .num("births", s.births).num("deaths", s.deaths).num("weddings", s.weddings).num("thefts", s.thefts).num("arrivals", s.arrivals).num("left", s.departures).num("mood", s.avgMood).num("food", s.foodDays).num("bread", T->price(Good::Bread)).num("grain", T->price(Good::Grain)).num("temp", w.temperature).num("mana", R->magic().mana).num("rain", w.rain).num("snow", w.snow ? 1 : 0).num("cloud", w.cloud)
    .num("lit", R->vigil().lit() ? 1 : 0).num("quest", int(R->vigil().stage)).num("mayor", T->mayor()).str("mayorName", T->mayor() >= 0 ? T->fullName(T->mayor()) : "").num("me", T->player()).num("hc", R->homestead().changes + R->realm().changes).num("rc", static_cast<int>(R->sites().size() * 1000 + R->roads().size())).num("col", R->colonyOf(view)).num("tents", R->colonyOf(view) >= 0 ? R->underCanvas(view) - R->journeysTo(view) + (view == R->playerTown() && home().households()[static_cast<size_t>(me.household)].home < 0 ? 1 : 0) : 0).raw("up", rising()).num("meL", home().people()[static_cast<size_t>(home().player())].act.place).num("meHere", view == R->playerTown() && R->depths().inside < 0 ? 1 : 0).num("in", int(R->depths().inside)).str("inName", R->depths().inside >= 0 ? R->history().marks[static_cast<size_t>(R->depths().inside)].name : "").num("hurt", me.injury).str("meName", me.given + (me.family.empty() ? "" : " " + me.family)).num("mePlace", me.act.place).str("meAt", home().activityText(me)).str("meJob", home().jobTitle(me)).num("coin", home().households()[static_cast<size_t>(me.household)].coin).raw("st", st.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_people() { Arr a; for (const Person& p : T->people()) if (p.alive && p.inTown && !p.player) a.add("[" + n(p.id) + "," + q(T->fullName(p.id)) + "," + n(T->age(p)) + "," + q(T->jobTitle(p)) + "]"); return done(a.end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_everyone() { Arr a; for (int i = 0; i < R->size(); ++i) { const Town& t = R->town(i); for (const Person& p : t.people()) if (p.alive && !p.player && ((p.inTown && !p.visitor) || p.away)) a.add("[" + n(p.id) + "," + q(t.fullName(p.id)) + "," + n(t.age(p)) + "," + q(t.jobTitle(p)) + "," + n(i) + "]"); } return done(a.end()); }
// What the town believes about something, which until a court has spoken may be nothing.
static const Case* caseFor(int t, const Event& e) { const Case* k = nullptr; if (e.origin < 0) for (const Case& c : R->justice().list) if (c.town == t && c.event == e.id && (c.verdict != Verdict::Innocent || !k)) k = &c; return k; }
static Id blamedFor(int t, const Event& e) { const Town& c = R->town(t); if (c.player() >= 0 && e.a == c.player()) return e.a; const Case* k = e.kind == Ev::Theft || e.kind == Ev::Fire || e.kind == Ev::Murdered ? caseFor(t, e) : nullptr; return k ? (k->verdict == Verdict::Guilty ? k->suspect : None) : e.kind == Ev::Theft && e.origin < 0 && !e.closed ? None : e.a; }
EMSCRIPTEN_KEEPALIVE const char* hz_person(int id) {
  if (!okP(id)) return done("null"); const Person& p = T->people()[static_cast<size_t>(id)]; static const Household nobody; const Household& h = p.household >= 0 ? T->households()[static_cast<size_t>(p.household)] : nobody; Id me = T->player();
  Arr rel, mem, day, life; std::vector<const Rel*> rs; for (const Rel& r : p.rels) if (r.other != me) rs.push_back(&r);
  auto kin = [&](const Rel& r) { const Person& o = T->people()[static_cast<size_t>(r.other)]; return p.partner == r.other || p.mother == r.other || p.father == r.other || o.mother == id || o.father == id; };
  std::sort(rs.begin(), rs.end(), [&](const Rel* a, const Rel* b) { float x = std::fabs(a->affection) + (kin(*a) ? 300.0f : 0.0f), y = std::fabs(b->affection) + (kin(*b) ? 300.0f : 0.0f); return x != y ? x > y : a->other < b->other; });
  int k = 0; for (const Rel* r : rs) { const Person& o = T->people()[static_cast<size_t>(r->other)]; Spot at{view, r->other, false}; if (k >= 14) break; if (!o.inTown && o.alive) { at = locate(o.soul); if (at.town < 0) continue; } ++k;
    std::string far = at.town == view && !at.away ? "" : at.away ? ", away on a journey" : ", in " + siteOf(at.town);
    rel.add("[" + n(at.id) + "," + q(T->fullName(r->other)) + "," + q(T->relationText(id, r->other) + (o.alive ? "" : ", dead") + far) + "," + n(r->affection) + "," + n(r->trust) + "," + n(at.town) + "]"); }
  std::vector<const Memory*> ms; for (const Memory& m : p.memories) ms.push_back(&m); std::sort(ms.begin(), ms.end(), [](const Memory* a, const Memory* b) { return a->event > b->event; });
  k = 0; for (const Memory* m : ms) { const Event* e = T->findEvent(m->event); if (!e || (m->blamed == id && blamedFor(view, *e) != id && e->a == id) || k++ >= 14) continue; mem.add("[" + q(T->describe(*e, m->blamed)) + "," + q(m->firsthand ? "" : m->from >= 0 ? T->people()[static_cast<size_t>(m->from)].given : "someone") + "," + n(int(m->retellings)) + "," + n(m->feeling) + "," + n(T->today() - m->day) + "," + n(m->blamed >= 0 && e->a >= 0 && m->blamed != e->a && blamedFor(view, *e) == e->a ? 1 : 0) + "]"); }
  for (size_t i = p.diary.size() > 16 ? p.diary.size() - 16 : 0; i < p.diary.size(); ++i) if (p.diary[i].act.kind != Act::Steal || p.player) day.add("[" + q(clockText(static_cast<int>(p.diary[i].t % kDay))) + "," + q(T->activityLine(p.diary[i].act, p)) + "," + n(static_cast<int>(T->today() - p.diary[i].t / kDay)) + "]");
  for (const LifeNote& l : p.life) if (const Event* e = T->findEvent(l.event)) life.add("[" + q(when(e->t)) + "," + q(T->describe(*e)) + "]");
  Arr line; const History& past = R->history(); { const Person* w = &p; const std::vector<int32_t> up = T->ancestors(p); for (int32_t f : up) {  // from parent back to the first anyone remembers
    if (f >= 0) { const Figure& g = past.figures[static_cast<size_t>(f)]; line.add("[" + n(int(f)) + ",-1," + q(past.nameOf(f)) + "," + q(R->history().lived(g)) + "]"); }
    else { const Id u = w->father >= 0 && T->people()[static_cast<size_t>(w->father)].born == w->born ? w->father : w->mother >= 0 ? w->mother : w->father; w = &T->people()[static_cast<size_t>(u)]; line.add("[-1," + n(u) + "," + q(T->fullName(u)) + "," + q(w->alive ? "living" : "died in living memory") + "]"); } } }
  Arr foes; if (p.house >= 0) for (int o = 0; o < static_cast<int>(past.houses.size()); ++o) if (past.grudge(p.house, o) > 35) { const int32_t e = past.lastBetween(p.house, o); foes.add("[" + n(o) + "," + q(past.houses[static_cast<size_t>(o)].name) + "," + q(e >= 0 ? past.whyIt(past.events[static_cast<size_t>(e)]) : "") + "]"); }
  const Rel* mine = me >= 0 ? T->findRel(id, me) : nullptr; const Journey* trip = p.away ? journeyOf(view, id) : nullptr;
  return done(Obj().num("id", id).str("name", T->fullName(id)).str("born", p.born != p.family ? p.born : "").num("age", T->age(p)).num("years", T->trueAge(p)).num("folk", int(p.folk)).str("folkName", folkInfo(p.folk).one).str("look", std::string(hairText(hairOf(p, T->age(p)))) + " hair, and " + habitText(habitOf(p))).num("alive", p.alive ? 1 : 0).num("here", p.inTown ? 1 : 0).num("fem", p.female ? 1 : 0).num("hair", int(p.hair)).num("build", int(p.build)).str("job", T->jobTitle(p)).str("god", T->age(p) >= 7 && !p.player ? lore::godFull(T->shownGod(p)) : "").num("biz", p.business >= 0 ? T->businesses()[static_cast<size_t>(p.business)].place : -1).num("boss", p.business >= 0 && T->businesses()[static_cast<size_t>(p.business)].owner == id ? 1 : 0).num("home", p.visitor ? p.lodging : h.home).num("vis", p.visitor ? 1 : 0).str("from", p.visitor && p.livesIn >= 0 ? siteOf(p.livesIn) : "").num("away", p.away ? 1 : 0).num("trip", trip ? trip->id : 0).num("place", p.act.place).num("act", int(p.act.kind))
    .str("now", T->activityText(p)).str("why", T->reasonText(p)).str("traits", T->personality(p)).str("quirk", T->quirk(p, 0)).str("quirk2", T->quirk(p, 1)).str("mood", T->moodText(p)).num("moodv", p.mood).str("hobby", hobbyName(p.hobby)).num("food", p.food).num("rest", p.rest).num("social", p.social).num("joy", p.joy).num("faith", p.faith).num("coin", h.coin).num("ill", p.illness)
    .str("toYou", mine ? T->relationText(id, me) : "stranger").num("aff", mine ? mine->affection : 0.0f).num("trust", mine ? mine->trust : 0.0f).num("fear", mine ? mine->fear : 0.0f).num("fac", int(p.faction)).num("rank", int(p.rank)).str("facName", p.faction >= 0 ? R->powers().list[static_cast<size_t>(p.faction)].name : "").str("rankName", p.faction >= 0 ? rankName(R->powers().list[static_cast<size_t>(p.faction)].kind, p.rank) : "").num("secret", p.faction >= 0 && R->powers().list[static_cast<size_t>(p.faction)].kind == PowerKind::Outlaw ? 1 : 0).num("house", int(p.house)).str("family", p.house >= 0 ? past.houses[static_cast<size_t>(p.house)].name : p.family).raw("line", line.end()).raw("foes", foes.end()).raw("rel", rel.end()).raw("mem", mem.end()).raw("day", day.end()).raw("life", life.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_place(int id) {
  if (!okL(id)) return done("null"); const Place& p = T->places()[static_cast<size_t>(id)]; Arr occ, res, staff, stock; std::string name = p.name, note;
  auto pr = [&](Id i, const std::string& x) { return "[" + n(i) + "," + q(T->fullName(i)) + "," + q(x) + "]"; };
  for (Id i : p.occupants) { const Person& o = T->people()[static_cast<size_t>(i)]; if (o.arriveT <= T->now() && !o.player) occ.add(pr(i, T->activityText(o))); }
  if (!p.built && name.empty()) name = "Empty ground";
  if (p.kind == PlaceKind::House) { name = p.yours ? (p.built ? "Your house" : "Your plot") : !p.built ? "Empty plot" : "Empty house"; if (p.household >= 0) { const Household& h = T->households()[static_cast<size_t>(p.household)]; if (!h.members.empty()) name = "The " + T->people()[static_cast<size_t>(h.members[0])].family + " house"; if (p.yours) name = "Your house"; for (Id i : h.members) res.add(pr(i, std::to_string(T->age(T->people()[static_cast<size_t>(i)])) + ", " + T->jobTitle(T->people()[static_cast<size_t>(i)]))); } }
  Obj o; int own = -1;
  if (p.business >= 0) { const Business& b = T->businesses()[static_cast<size_t>(p.business)]; own = b.owner; for (Id i : b.staff) staff.add(pr(i, T->jobTitle(T->people()[static_cast<size_t>(i)]))); for (int g = 0; g < kGoods; ++g) if (b.stock[g] >= 1) stock.add("[" + q(goodInfo(static_cast<Good>(g)).name) + "," + n(int(b.stock[g])) + "," + n(T->price(static_cast<Good>(g))) + "]"); o.num("civic", b.civic ? 1 : 0); if (!b.open) note = "Closed. Nobody is running it."; else if (!b.civic) note = b.coin < 60 ? "Struggling to pay its people." : b.coin > 550 ? "Doing well." : "Getting by."; }
  if (p.kind == PlaceKind::House && p.household >= 0) for (Id i : T->households()[static_cast<size_t>(p.household)].members) { const Person& b = T->people()[static_cast<size_t>(i)]; if (b.alive && T->today() - b.birthDay < 9) { note = "There is a lamp in the window for the new baby. It will burn for nine nights."; break; } }
  if (p.fire > 0) note = "On fire."; else if (p.damage >= 0.5f) note = "Too badly burned to use."; else if (p.damage > 0.05f) note = "Damaged by fire, under repair."; if (!p.built && p.yours) note = "The ground is yours."; else if (!p.built) note = R->colonyOf(view) >= 0 ? "Bare ground, for now." : "Nobody has built here yet. The town builds when homes run short.";
  int pays = -1; if (p.business >= 0) for (const Racket& k : R->powers().rackets) if (k.town == view && k.business == p.business) pays = k.by;
  int ours = -1; if (own >= 0) ours = T->people()[static_cast<size_t>(own)].faction;
  Arr graves; int32_t statue = -1; const History& past = R->history(); if (p.kind == PlaceKind::Square) { statue = past.places[static_cast<size_t>(view)].hero; if (statue >= 0) { note = "A statue of " + past.nameOf(statue) + " stands here."; for (const Past& e : past.events) if (e.who == statue && (e.kind == PastKind::Slain || e.kind == PastKind::Saint || e.kind == PastKind::Battle || e.kind == PastKind::Siege || e.kind == PastKind::Founded)) { note += " " + past.tell(e) + "."; break; } } }
  if (p.kind == PlaceKind::Graveyard) { int k = 0; note = "The oldest stones can't be read any more."; for (size_t i = past.figures.size(); i-- > 0 && k < 40;) { const Figure& f = past.figures[i]; if (f.home != view || f.died == 0 || f.died - f.born < 16) continue; ++k; graves.add("[" + n(int(f.id)) + "," + q(past.nameOf(f.id)) + "," + q(R->history().lived(f)) + "]"); } }
  return done(o.raw("graves", graves.end()).num("statue", int(statue)).num("pays", pays).num("ours", ours).num("id", id).str("name", name).str("kind", placeKindName(p.kind)).num("biz", p.business >= 0 ? 1 : 0).num("owner", own).str("note", note).num("out", p.outdoor ? 1 : 0).num("built", p.built ? 1 : 0).num("lamp", T->windowLamp(id) ? 1 : 0).raw("occ", occ.end()).raw("res", res.end()).raw("staff", staff.end()).raw("stock", stock.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_cases() {
  Arr a; const auto& l = R->justice().list; const int32_t day = static_cast<int32_t>(R->now() / kDay); int shown = 0;
  for (int pass = 0; pass < 2; ++pass) for (size_t i = l.size(); i-- > 0 && shown < 24;) { const Case& k = l[i]; if (k.town != view || (k.stage == CaseStage::Closed) != (pass == 1) || (pass == 1 && day - k.closed > 60)) continue; ++shown; a.add("[" + n(int(k.id)) + "," + n(int(k.stage)) + "," + n(int(k.verdict)) + "," + q(R->caseText(k.id)) + "," + n(int(k.kind)) + "]"); }
  const int32_t s = R->summons(); const Case* k = R->justice().find(s); return done(Obj().raw("list", a.end()).num("call", int(s)).num("where", k ? int(k->town) : -1).num("left", k ? int(k->trial - day) : 0).str("text", k ? R->caseText(s) : "").num("coin", home().households()[static_cast<size_t>(home().people()[static_cast<size_t>(home().player())].household)].coin).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_case(int id) {
  const Case* k = R->justice().find(id); if (!k || k->town != view) return done("null"); Arr clues, said, who; int found = 0; for (const Clue& c : k->clues) if (c.found) { ++found; clues.add(q(R->clueText(*k, c))); }
  for (const Statement& s : k->said) said.add("[" + n(int(s.who)) + "," + q(T->fullName(s.who)) + "," + n(int(s.named)) + "," + q(T->fullName(s.named)) + "," + n(s.saw ? 1 : 0) + "]");
  std::vector<std::pair<float, Id>> l; if (found || !k->said.empty()) for (const Person& p : T->people()) if (p.alive && p.inTown && !p.visitor && !p.player && T->age(p) >= 14) if (const float f = R->proof(id, p.id); f > 0.15f) l.push_back({f, p.id}); std::sort(l.begin(), l.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
  for (size_t i = 0; i < l.size() && i < 12; ++i) who.add("[" + n(int(l[i].second)) + "," + q(T->fullName(l[i].second)) + "," + q(T->jobTitle(T->people()[static_cast<size_t>(l[i].second)])) + "," + n(l[i].first) + "]");
  return done(Obj().num("id", id).num("stage", int(k->stage)).num("verdict", int(k->verdict)).str("text", R->caseText(id)).num("place", k->place).num("kind", int(k->kind)).num("fit", static_cast<int>(l.size())).num("left", found < static_cast<int>(k->clues.size()) ? 1 : 0).num("suspect", k->suspect).str("name", k->suspect >= 0 ? T->fullName(k->suspect) : "").num("spoken", k->spoken ? 1 : 0).num("mine", k->suspect >= 0 && k->suspect == T->player() ? 1 : 0).num("days", static_cast<int>(R->now() / kDay) - int(k->opened)).raw("clues", clues.end()).raw("said", said.end()).raw("who", who.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_law(int what, int id, int who) {
  DeedResult r; switch (what) { case 0: r = R->examine(id); break; case 1: r = R->question(id, who); break; case 2: r = R->accuse(id, who); break; case 3: r = R->testify(id, who != 0); break; default: r = R->standTrial(static_cast<Answer>(clampi(what - 4, 0, 3)), who); break; }
  R->sync(); return done(result(r));
}
EMSCRIPTEN_KEEPALIVE const char* hz_customs() {
  const Customs& w = R->customs(); Arr inv, con, won, kin; Season s = Season::Spring; const int days = R->festivalDays(&s), mt = R->playerTown(); const Town& c = R->town(mt); const int32_t day = static_cast<int32_t>(R->now() / kDay); const bool on = R->festivalNow(mt) != nullptr;
  const auto nm = [&](Id i) { return i < 0 ? std::string() : i == c.player() ? std::string("You") : c.fullName(i); };
  for (const Invite& v : R->invitations()) { const int wait = static_cast<int>(v.start / kDay) - day; inv.add("[" + n(v.index) + "," + n(int(v.kind)) + "," + q(nm(v.a)) + "," + q(nm(v.b)) + "," + n(v.place) + "," + q(c.places()[static_cast<size_t>(v.place)].name) + "," + n(wait) + "," + q(clockText(static_cast<int>(v.start % kDay))) + "," + n(v.start - R->now() <= 300 ? 1 : 0) + "," + n(v.close ? 1 : 0) + "]"); }
  for (int k = 0; k < kContests; ++k) { const Contest x = static_cast<Contest>(k); const std::string no = R->contestRefusal(x); con.add("[" + n(k) + "," + q(contestName(x)) + "," + q(clockText(contestHour(x) * 60)) + "," + q(no) + "," + n(w.knack[k]) + "," + n(int(w.won[k])) + "]"); }
  int shown = 0; for (size_t i = w.wins.size(); i-- > 0 && shown < 12;) if (w.wins[i].town == view) { ++shown; won.add("[" + q(w.wins[i].name) + "," + q(contestName(w.wins[i].what)) + "," + n(int(day - w.wins[i].day)) + "," + n(w.wins[i].soul == kPlayerSoul ? 1 : 0) + "]"); }
  for (const Oath& o : w.kin) if (o.a == kPlayerSoul || o.b == kPlayerSoul) { const int32_t other = o.a == kPlayerSoul ? o.b : o.a; for (int t = 0; t < R->size(); ++t) { bool got = false; for (const Person& p : R->town(t).people()) if (p.soul == other && (p.inTown || p.away || !p.alive) && !p.visitor) { kin.add("[" + n(t) + "," + n(int(p.id)) + "," + q(R->town(t).fullName(p.id)) + "," + n(p.alive ? 1 : 0) + "]"); got = true; break; } if (got) break; } }
  return done(Obj().num("days", days).str("name", festivalName(s)).num("on", on ? 1 : 0).str("here", on ? festivalName(dateOf(R->now()).season) : "").raw("inv", inv.end()).raw("con", con.end()).raw("won", won.end()).raw("kin", kin.end()).str("noStory", R->showRefusal(Contest::Story)).str("noMusic", R->showRefusal(Contest::Music)).num("story", w.knack[static_cast<size_t>(Contest::Story)]).num("music", w.knack[static_cast<size_t>(Contest::Music)]).num("coin", home().households()[static_cast<size_t>(home().people()[static_cast<size_t>(home().player())].household)].coin).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_revel(int what, int a, int b) {
  DeedResult r; switch (what) { case 0: r = R->attend(a); break; case 1: r = R->compete(static_cast<Contest>(clampi(a, 0, kContests - 1))); break; case 2: r = R->perform(a ? Contest::Music : Contest::Story); break; case 3: r = R->dice(a, b != 0); break; default: r = R->swearKin(a); break; }
  R->sync(); return done(result(r));
}
// Invitations and promises, what has been told in confidence, and what one person wants. id: whose panel it is, or -1.
EMSCRIPTEN_KEEPALIVE const char* hz_near(int id) {
  const Nearness& w = R->nearness(); const int mt = R->playerTown(), day = static_cast<int>(R->now() / kDay); Arr outs, told, notes, ways, along; if (mt < 0) return done("null"); const Town& c = R->town(mt); const bool one = id >= 0 && id < static_cast<int>(c.people().size()) && R->playerTown() == view;
  for (int32_t k : R->outingsOpen()) { const Outing& o = *w.find(k); if (one && (o.who != id || o.town != mt)) continue; const std::string no = R->outingRefusal(k); outs.add("[" + n(int(k)) + "," + q(R->outingText(k)) + "," + n(int(o.state)) + "," + q(no) + "," + n(int(o.who)) + "," + n(int(o.town)) + "]"); }
  for (size_t i = w.told.size(); i-- > 0;) { const Confidence& t = w.told[i]; if (one && t.soul != c.people()[static_cast<size_t>(id)].soul) continue; const Spot at = locate(t.soul); if (at.town < 0) continue; told.add("[" + n(int(i)) + "," + q(R->town(at.town).fullName(at.id)) + "," + q(t.text) + "," + n(day - int(t.day)) + "," + n(int(t.state)) + "," + n(at.id) + "," + n(at.town) + "," + n(int(t.town == mt)) + "]"); }
  for (size_t i = w.notes.size(), k = 0; i-- > 0 && k < 5; ++k) notes.add("[" + n(day - int(w.notes[i].day)) + "," + q(w.notes[i].text) + "]");
  Obj o; o.raw("outs", outs.end()).raw("told", told.end()).raw("notes", notes.end());
  if (one) { for (const HopeWay& h : R->hopeWays(id)) ways.add("[" + n(h.way) + "," + n(h.other) + "," + q(h.label) + "]"); for (OutingKind k : {OutingKind::Supper, OutingKind::Drink, OutingKind::Walk, OutingKind::Hobby}) if (R->alongRefusal(id, k).empty()) along.add("[" + n(int(k)) + "," + q(k == OutingKind::Supper ? "Ask them to supper" : k == OutingKind::Drink ? "Ask them for a drink" : k == OutingKind::Walk ? "Ask them for a walk" : std::string("Ask to join them, ") + hobbyName(c.people()[static_cast<size_t>(id)].hobby)) + "]"); o.str("hope", R->hopeText(id)).raw("ways", ways.end()).raw("along", along.end()); }
  return done(o.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_near_do(int what, int a, int b, int c) {
  DeedResult r; switch (what) { case 0: r = R->answerOuting(a, true); break; case 1: r = R->answerOuting(a, false); break; case 2: r = R->keepOuting(a); break; case 3: r = R->confide(a); break; case 4: r = R->askAlong(a, static_cast<OutingKind>(clampi(b, 0, kOutings - 1))); break; case 5: r = R->betray(a, b); break; default: r = R->helpHope(a, b, c); break; }
  R->sync(); return done(result(r));
}
// ---------- the night the Lantern Spire went out
EMSCRIPTEN_KEEPALIVE int hz_spire_news() { return !R->vigil().lit() && !R->vigil().shown ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE const char* hz_quest(int id) {
  const Vigil& v = R->vigil(); const int mt = R->playerTown(), day = static_cast<int>(R->now() / kDay); if (mt < 0) return done("null"); const Town& c = R->town(mt); const bool one = id >= 0 && id < static_cast<int>(c.people().size()) && mt == view;
  if (one) return done(Obj().num("stage", int(v.stage)).str("stranger", R->strangerText(id)).num("met", v.stranger(c.people()[static_cast<size_t>(id)].soul) ? int(v.stranger(c.people()[static_cast<size_t>(id)].soul)->met) : -1).num("small", R->smallRefusal(id).empty() ? 1 : 0).num("offer", v.friend_ >= 0 && v.friend_ == c.people()[static_cast<size_t>(id)].soul ? 1 : 0).end());
  Arr blame, lost, dear, notes; for (int t = 0; t < R->size(); ++t) if (const std::string b = R->spireBlame(t); !b.empty()) blame.add(q(b));
  for (Id i : R->spireLost()) { const Person& p = c.people()[static_cast<size_t>(i)]; lost.add("[" + n(int(i)) + "," + q(c.fullName(i)) + "," + q(v.lost(p.soul)->given ? "gave something to the light" : lossText(v.lost(p.soul)->kind)) + "]"); }
  for (int32_t s : R->spireDear()) { const Spot at = locate(s); if (at.town < 0) continue; const Town& w = R->town(at.town); dear.add("[" + n(int(s)) + "," + q(w.fullName(at.id)) + "," + q(w.relationText(w.player(), at.id)) + "," + n(at.town) + "]"); }
  for (size_t i = v.notes.size(), k = 0; i-- > 0 && k < 12; ++k) notes.add("[" + n(day - int(v.notes[i].day)) + "," + q(v.notes[i].text) + "]");
  std::string who; int fid = -1, ft = -1; if (v.friend_ >= 0) { const Spot at = locate(v.friend_); if (at.town >= 0) { who = R->town(at.town).fullName(at.id); fid = at.id; ft = at.town; } }
  return done(Obj().num("stage", int(v.stage)).num("lit", v.lit() ? 1 : 0).num("climbed", v.climbed ? 1 : 0).num("days", day - int(v.dark)).str("hint", R->spireHint()).str("no", R->spireRefusal()).num("mins", R->landmarkMinutes(R->spireMark())).num("mark", R->spireMark()).str("opening", v.opening).str("closing", v.closing)
    .raw("blame", blame.end()).raw("lost", lost.end()).raw("dear", dear.end()).raw("notes", notes.end()).str("offer", R->offerText()).str("who", who).num("fid", fid).num("ft", ft).num("willing", static_cast<int>(v.willing.size())).num("need", kSmallNeed).num("towns", R->smallTowns()).num("ntowns", kSmallTowns).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_quest_do(int what, int a) {
  DeedResult r{true, ""}; switch (what) { case 0: R->spireShown(); break; case 1: r = R->askSpire(a); break; case 2: r = R->climbSpire(); break; case 3: r = R->giveOwn(a); break; case 4: r = R->takeOffer(); break; case 5: r = R->refuseOffer(); break; case 6: r = R->askSmall(a); break; case 7: r = R->lightTogether(); break; case 8: r = R->leaveDark(); break; default: r = R->meetAgain(a); break; }
  R->sync(); return done(result(r));
}
// ---------- black dogs
EMSCRIPTEN_KEEPALIVE int hz_dog_news() { return R->omen().state == DogState::Near && !R->omen().shown ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE const char* hz_dog() {
  const Omen& w = R->omen(); const int day = static_cast<int>(R->now() / kDay); Arr notes; for (size_t i = w.notes.size(), k = 0; i-- > 0 && k < 8; ++k) notes.add("[" + n(day - int(w.notes[i].day)) + "," + q(w.notes[i].text) + "]");
  const bool me = w.soul == kPlayerSoul; Spot at; at.town = -1; if (w.state == DogState::Near && !me) at = locate(w.soul); const int hour = static_cast<int>(R->now() % kDay) / 60;
  return done(Obj().num("near", w.state == DogState::Near ? 1 : 0).num("me", me ? 1 : 0).num("known", w.known ? 1 : 0).num("night", hour >= 20 || hour < 5 ? 1 : 0).num("walked", w.walked == day ? 1 : 0).num("tried", w.tried == day ? 1 : 0).num("p", at.town >= 0 ? at.id : -1).num("t", at.town).str("name", at.town >= 0 ? R->town(at.town).fullName(at.id) : "").str("text", R->dogText()).str("no", R->dogRefusal()).str("opening", w.opening).raw("notes", notes.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_dog_do(int what) { DeedResult r{true, ""}; switch (what) { case 0: R->dogShown(); break; case 1: r = R->followDog(); break; case 2: r = R->warnDog(); break; default: r = R->stayBy(); break; } R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_five() {
  const Guilds& w = R->guilds(); const int mt = R->playerTown(); const Town& c = R->town(mt); const int day = static_cast<int>(R->now() / kDay); Arr hands, jobs, notes;
  for (int h = 0; h < kHands; ++h) { const Hand x = static_cast<Hand>(h); Arr who; for (Id i : R->handPeople(x)) who.add("[" + n(int(i)) + "," + q(c.fullName(i)) + "," + q(c.jobTitle(c.people()[static_cast<size_t>(i)])) + "]"); hands.add("[" + n(h) + "," + q(handName(x)) + "," + q(handTrade(x)) + "," + n(int(w.rank[h])) + "," + q(handRank(w.rank[h])) + "," + n(w.standing[h]) + "," + n(hiddenHand(x) ? 1 : 0) + "," + who.end() + "," + n(int(w.mine[h])) + "," + q(w.rank[h] ? "" : R->joinRefusal(x)) + "]"); }
  for (int32_t id : R->jobsHere()) { const Job& j = *w.find(id); const bool mine = j.state == JobState::Taken; Arr ways; if (mine) { const std::vector<std::string> all = R->jobWays(id); for (size_t i = 0; i < all.size(); ++i) ways.add("[" + q(all[i]) + "," + q(R->jobRefusal(id, static_cast<int>(i))) + "]"); } const bool warn = (j.kind == JobKind::Kill || j.kind == JobKind::Steal || j.kind == JobKind::Curse) && j.town == mt; jobs.add("[" + n(int(id)) + "," + n(int(handOf(j.kind))) + "," + n(mine ? 1 : 0) + "," + n(R->jobPay(id)) + "," + n(int(j.due) - day) + "," + q(R->jobText(id)) + "," + ways.end() + "," + n(warn ? 1 : 0) + "," + n(j.kind == JobKind::Find && j.town == mt ? int(j.ref) : -1) + "," + n(int(j.kind)) + "]"); }
  for (size_t i = w.notes.size(), k = 0; i-- > 0 && k < 8; ++k) notes.add("[" + n(day - int(w.notes[i].day)) + "," + q(w.notes[i].text) + "]");
  return done(Obj().raw("hands", hands.end()).raw("jobs", jobs.end()).raw("notes", notes.end()).str("town", c.name()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_five_do(int what, int a, int b) {
  DeedResult r; switch (what) { case 0: r = R->takeJob(a); break; case 1: r = R->workJob(a, b); break; case 2: r = R->dropJob(a); break; case 3: r = R->warnOf(a); break; case 4: r = R->seekHand(static_cast<Hand>(clampi(a, 0, kHands - 1))); break; case 5: r = R->joinHand(a); break; case 6: r = R->leaveHand(static_cast<Hand>(clampi(a, 0, kHands - 1))); break; default: r = R->turnIn(a); break; }
  R->sync(); return done(result(r));
}
EMSCRIPTEN_KEEPALIVE const char* hz_kept() {
  const Animals& w = R->kept(); const int mt = R->playerTown(); const Town& c = R->town(mt); const int day = static_cast<int>(R->now() / kDay); Arr mine, sale, wait, here; static const char* const label[] = {"Feed it", "Sit with it", "Train it", "Beat it"};
  for (int32_t id : R->myAnimals()) { const Animal& a = *w.find(id); Arr care; for (int k = 0; k < 4; ++k) care.add("[" + q(label[k]) + "," + q(R->careRefusal(id, static_cast<Care>(k))) + "]");
    mine.add(Obj().num("id", int(id)).str("name", a.name).str("kind", kinName(a.kind)).str("text", R->animalText(id)).num("trust", a.trust).num("fed", a.fed).num("skill", a.skill).num("with", a.with ? 1 : 0).num("ride", w.riding == id ? 1 : 0).num("big", ridden(a.kind) ? 1 : 0).str("noRide", R->rideRefusal(id)).str("noCome", R->alongRefusal(id)).str("where", a.with ? "With you" : "In " + siteOf(a.town)).num("here", a.with || a.town == mt ? 1 : 0).raw("care", care.end()).end()); }
  for (const AnimalSale& s : R->animalsForSale()) sale.add("[" + n(int(s.kind)) + "," + q(kinName(s.kind)) + "," + n(s.price) + "]");
  for (int32_t id : R->waitingHere()) { const Animal& a = *w.find(id); const Id at = R->animalPlace(id); wait.add("[" + n(int(id)) + "," + q(a.name) + "," + q(R->animalText(id)) + "," + n(int(at)) + "," + q(at >= 0 ? c.places()[static_cast<size_t>(at)].name : "") + "," + q(R->careRefusal(id, Care::Feed)) + "," + q(R->careRefusal(id, Care::Sit)) + "," + n(a.drawn) + "]"); }
  for (int32_t id : R->animalsHere()) { const Animal& a = *w.find(id); if (a.owner >= 0) here.add("[" + n(int(id)) + "," + q(a.name) + "," + q(R->animalText(id)) + "," + q(R->careRefusal(id, Care::Sit)) + "]"); }
  return done(Obj().raw("mine", mine.end()).raw("sale", sale.end()).raw("wait", wait.end()).raw("here", here.end()).str("news", day - w.newsDay < 3 ? w.news : "").num("egg", w.hatches > 0 ? int(w.hatches) - day : -1).num("speak", R->speakRefusal().empty() ? 1 : 0).str("town", c.name()).num("coin", c.households()[static_cast<size_t>(c.people()[static_cast<size_t>(c.player())].household)].coin).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_kept_do(int what, int a, int b) {
  DeedResult r; switch (what) { case 0: r = R->careFor(a, static_cast<Care>(clampi(b, 0, 3))); break; case 1: r = R->takeAlong(a, b != 0); break; case 2: r = R->ride(a); break; case 3: r = R->buyAnimal(static_cast<Kin>(clampi(a, 0, kKins - 1))); break; case 4: r = R->letGo(a); break; case 5: r = R->speakWith(a); break; case 6: r = R->approach(a, static_cast<Manner>(clampi(b, 0, 2))); break; default: r = R->takeEgg(a); break; }
  R->sync(); return done(result(r));
}
EMSCRIPTEN_KEEPALIVE int hz_kept_name(int id, const char* name) { return R->nameAnimal(id, name) ? 1 : 0; }
// Dogs of the settlement on screen, and whoever each of them is with: a person, or else a place. Then what the player has along.
EMSCRIPTEN_KEEPALIVE const char* hz_pets() {
  Arr a; for (const Animal& x : R->kept().list) { if (x.owner == kPlayerSoul) { if (x.with && view == R->playerTown()) a.add("[" + n(int(x.id)) + "," + n(int(T->player())) + ",-1," + n(int(x.kind)) + "," + n(int(x.coat)) + "," + n(R->kept().riding == x.id ? 1 : 0) + "]"); continue; } if (x.town != view || x.kind != Kin::Dog) continue; Id o = None; if (x.owner >= 0) for (const Person& p : T->people()) if (p.soul == x.owner) { o = p.id; break; } a.add("[" + n(int(x.id)) + "," + n(int(o)) + "," + n(o >= 0 ? -1 : int(R->animalPlace(x.id))) + "," + n(int(x.kind)) + "," + n(int(x.coat)) + ",0]"); }
  return done(a.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_wooing(int band) {
  const Band* b = R->wilds().find(band); if (!b) return done("null"); const bool egg = b->kind == Beast::Gryphon; Arr w; for (int k = 0; k < 3; ++k) { const Manner m = static_cast<Manner>(k); w.add("[" + q(R->approachRefusal(band, m)) + "," + n(R->approachOdds(band, m) * 100) + "]"); }
  return done(Obj().num("can", kinOf(b->kind) != Kin::Count ? 1 : 0).num("egg", egg ? 1 : 0).str("noEgg", egg ? R->eggRefusal(band) : "").num("eggP", egg ? R->eggOdds(band) * 100 : 0).num("won", R->wooed(band)).raw("ways", w.end()).num("mins", R->huntMinutes(band, Way::Stalk)).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_news(int max) {
  Arr a; const auto& ev = T->events(); int k = 0; for (size_t i = ev.size(); i-- > 0 && k < max;) { const Event& e = ev[i]; bool mine = T->player() >= 0 && (e.a == T->player() || e.b == T->player()); if (e.weight < 1 && !mine) continue; ++k; const Id by = blamedFor(view, e); const bool secret = by != e.a;  /* an unsolved crime stays unsolved */ a.add("[" + n(int(e.id)) + "," + q(when(e.t)) + "," + q(secret ? T->describe(e, by) : T->describe(e)) + "," + n(secret ? by : e.a >= 0 ? e.a : e.b) + "," + n(e.place) + "," + n(int(e.weight)) + "," + n(int(e.kind)) + "]"); }
  return done(a.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_talk(int id, int topic, int about) { if (!okP(id) || view != R->playerTown()) return done("\"\""); std::string s = T->talk(id, static_cast<Topic>(clampi(topic, 0, 23)), about); R->sync(); return done(q(s)); }
EMSCRIPTEN_KEEPALIVE const char* hz_deed(int d, int target, int about, int amount) { if (view != R->playerTown()) return done(result({false, "You are not there."})); DeedResult r = T->deed(static_cast<Deed>(clampi(d, 0, 12)), target, about, amount); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_goto(int place) { if (view != R->playerTown()) return done(result({false, "You are not there."})); DeedResult r = T->goTo(place); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE void hz_fate(int k, int place) { if (k == 0) T->igniteBuilding(place); else if (k == 1) T->failHarvest(); else T->startFever(); }
EMSCRIPTEN_KEEPALIVE uint8_t* hz_save() { blob = R->save(); return blob.data(); }
EMSCRIPTEN_KEEPALIVE int hz_save_size() { return static_cast<int>(blob.size()); }
EMSCRIPTEN_KEEPALIVE uint8_t* hz_load_buf(int size) { blob.assign(static_cast<size_t>(std::max(0, size)), 0); return blob.data(); }
EMSCRIPTEN_KEEPALIVE int hz_load() { auto t = std::make_unique<Region>(); if (!t->load(blob) || t->playerTown() < 0) return 0; R = std::move(t); hz_view(R->playerTown()); return 1; }
EMSCRIPTEN_KEEPALIVE double hz_now() { return static_cast<double>(R->now()); }
EMSCRIPTEN_KEEPALIVE const char* hz_about_me() {
  Arr where; std::vector<std::pair<Minute, std::string>> ev;
  for (int i = 0; i < R->size(); ++i) {
    const Town& t = R->town(i); const Id me = t.player(); if (me < 0) continue;
    int good = 0, bad = 0, known = 0, heard = 0; for (const Person& p : t.people()) if (p.alive && p.inTown && !p.player) { if (const Rel* r = t.findRel(p.id, me)) { ++known; good += r->affection > 8; bad += r->affection < -8; } bool h = false; for (const Memory& m : p.memories) if (m.blamed == me) { const Event* e = t.findEvent(m.event); h |= e && e->origin >= 0; } heard += h; }
    if (known || heard) where.add("[" + n(i) + "," + n(known) + "," + n(good) + "," + n(bad) + "," + n(heard) + "," + n(t.stats().population) + "]");
    int k = 0; const auto& all = t.events(); for (size_t x = all.size(); x-- > 0 && k < 12;) {
      const Event& e = all[x]; if (e.origin >= 0 || (e.a != me && e.b != me && e.kind != Ev::Rumour)) continue; int knows = 0, second = 0, far = 0, places = 0;
      for (const Person& p : t.people()) if (!p.player && p.alive && p.inTown) for (const Memory& m : p.memories) if (m.event == e.id) { ++knows; second += !m.firsthand; }
      for (int o = 0; o < R->size(); ++o) if (o != i) { const Town& w = R->town(o); int here = 0; for (const Event& f : w.events()) if (f.origin == i && f.originId == e.id) for (const Person& p : w.people()) if (!p.player && p.alive && p.inTown) for (const Memory& m : p.memories) here += m.event == f.id; far += here; places += here > 0; }
      if (!knows && !far) continue; ++k; ev.push_back({e.t, "[" + q((e.kind == Ev::Rumour ? "The rumour: " : "") + t.describe(e)) + "," + n(knows) + "," + n(second) + "," + n(far) + "," + n(places) + "," + n(i) + "]"}); }
  }
  std::stable_sort(ev.begin(), ev.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); Arr l; for (size_t i = 0; i < ev.size() && i < 14; ++i) l.add(ev[i].second);
  return done(Obj().raw("in", where.end()).raw("ev", l.end()).end());
}

// ---------- a life of their own
EMSCRIPTEN_KEEPALIVE const char* hz_own() {
  Obj o; const int at = R->playerTown(), day = static_cast<int>(R->now() / kDay); const Town& here = home(); const Person& me = here.people()[static_cast<size_t>(here.player())]; const int ht = R->homeTown(), lt = R->loveTown();
  o.num("folk", int(me.folk)).num("age", here.age(me)).num("fem", me.female ? 1 : 0).num("mt", at).num("met", static_cast<int>(me.rels.size())).num("preg", me.pregnantUntil > 0 ? std::max(1, (me.pregnantUntil - day) / 28 + 1) : 0);
  if (ht >= 0) { const Town& t = R->town(ht); const Hearth& h = t.hearth(); const Id id = t.playerHome(); const Household& hh = t.households()[static_cast<size_t>(t.people()[static_cast<size_t>(t.player())].household)];
    o.raw("home", Obj().num("t", ht).num("id", id).num("own", h.bought || hh.members.size() > 1 ? 1 : 0).num("rent", t.homeRent(id)).num("price", t.homePrice(id)).num("due", std::max(0, h.rentDue - day)).num("missed", h.missed).num("rooms", static_cast<int>(t.places()[static_cast<size_t>(id)].rooms.size())).num("ok", t.places()[static_cast<size_t>(id)].usable() ? 1 : 0).num("many", static_cast<int>(hh.members.size())).num("coin", hh.coin).end()); }
  else { std::vector<const Place*> l; for (const Place& p : here.places()) if (p.kind == PlaceKind::House && p.household < 0 && p.usable()) l.push_back(&p); std::stable_sort(l.begin(), l.end(), [&](const Place* a, const Place* b) { return here.homePrice(a->id) < here.homePrice(b->id); }); Arr free; for (size_t k = 0; k < 4 && k < l.size(); ++k) { const size_t i = l.size() <= 4 ? k : k * (l.size() - 1) / 3; free.add("[" + n(l[i]->id) + "," + n(static_cast<int>(l[i]->rooms.size())) + "," + n(here.homeRent(l[i]->id)) + "," + n(here.homePrice(l[i]->id)) + "]"); } o.raw("free", free.end()); }
  Arr plots, mine; bool busy = false; for (const Dwelling& h : R->homestead().houses) { busy |= !h.done; const int k = R->houseAt(h.town, h.place); if (h.done && h.town == ht && h.place == R->town(ht).playerHome()) continue; mine.add("[" + n(int(h.town)) + "," + n(h.place) + "," + n(h.done ? 1 : 0) + "," + n(h.work / std::max(1.0f, R->houseHours(k))) + "]"); }
  if (!busy) { std::vector<const Place*> l; for (const Place& p : here.places()) if (p.kind == PlaceKind::House && !p.built && !p.yours) l.push_back(&p); std::stable_sort(l.begin(), l.end(), [](const Place* a, const Place* b) { return a->tw * a->th < b->tw * b->th; }); for (size_t k = 0; k < 3 && k < l.size(); ++k) { const Place& p = *l[l.size() <= 3 ? k : k * (l.size() - 1) / 2]; plots.add("[" + n(p.id) + "," + n(p.tw * 2) + "," + n(p.th * 2) + "," + n(R->plotPrice(p.id)) + "]"); } }
  o.raw("plots", plots.end()).raw("raised", mine.end()); Arr jobs; for (int i = 0; i < R->size(); ++i) { const Town& t = R->town(i); if (t.player() < 0) continue; const Person& p = t.people()[static_cast<size_t>(t.player())]; if (p.business < 0) continue; const Business& b = t.businesses()[static_cast<size_t>(p.business)]; const bool mine = b.owner == p.id && !b.civic;
    jobs.add(Obj().num("t", i).num("l", b.place).str("name", b.name).num("mine", mine ? 1 : 0).num("skill", p.skill[static_cast<int>(b.kind)]).num("reg", t.hearth().regular ? 1 : 0).num("left", t.hearth().shiftDay == t.today() ? std::max(0, 2 - t.hearth().shifts) : 2).num("box", mine ? b.coin : 0.0f).num("take", b.incomeAvg).num("staff", static_cast<int>(b.staff.size())).num("slots", int(b.slots)).num("bad", int(b.troubledWeeks)).end()); }
  o.raw("jobs", jobs.end());
  if (lt >= 0) { const Town& t = R->town(lt); const Person& p = t.people()[static_cast<size_t>(t.player())]; const Person& m = t.people()[static_cast<size_t>(p.partner)]; const Rel* r = t.findRel(m.id, p.id); int wed = -1; for (const Gathering& g : t.gatherings()) if (g.kind == GatherKind::Wedding && (g.a == p.id || g.b == p.id) && !g.held) wed = static_cast<int>(g.start / kDay) - day;
    o.raw("love", Obj().num("t", lt).num("id", m.id).str("name", t.fullName(m.id)).num("bond", int(p.bond)).num("days", day - p.bondDay).num("aff", r ? r->affection : 0.0f).num("wed", wed).num("preg", m.pregnantUntil > 0 ? std::max(1, (m.pregnantUntil - day) / 28 + 1) : 0).num("hopes", t.hearth().hopes ? 1 : 0).num("can", p.female != m.female ? 1 : 0).num("away", m.inTown ? 0 : 1).end()); }
  Arr kids, heirs, line; std::vector<int32_t> seen; for (int i = 0; i < R->size(); ++i) { const Town& t = R->town(i); if (t.player() < 0) continue; for (Id c : t.people()[static_cast<size_t>(t.player())].children) { const Person& k = t.people()[static_cast<size_t>(c)]; if (std::find(seen.begin(), seen.end(), k.soul) != seen.end()) continue; seen.push_back(k.soul); const Spot sp = locate(k.soul); if (sp.town < 0) continue; const Town& u = R->town(sp.town); kids.add("[" + n(sp.id) + "," + n(sp.town) + "," + q(u.fullName(sp.id)) + "," + n(u.age(u.people()[static_cast<size_t>(sp.id)])) + "," + q(u.jobTitle(u.people()[static_cast<size_t>(sp.id)])) + "]"); } }
  const Life& l = R->life(); for (const Heir& h : R->heirs()) { const Town& t = R->town(h.town); heirs.add("[" + n(int(h.soul)) + "," + n(h.who) + "," + n(int(h.town)) + "," + q(t.fullName(h.who)) + "," + q(h.how) + "," + n(t.age(t.people()[static_cast<size_t>(h.who)])) + "," + n(l.chosen == h.soul ? 1 : 0) + "]"); }
  for (const Forebear& f : l.line) line.add("[" + q(f.name) + "," + n(static_cast<int>(f.born / kDaysPerYear)) + "," + n(static_cast<int>(f.ended / kDaysPerYear)) + "," + n(f.died ? 1 : 0) + "," + q(siteOf(f.town)) + "," + q(f.heir) + "]");
  return done(o.raw("kids", kids.end()).raw("heirs", heirs.end()).raw("line", line.end()).num("dying", l.dying ? std::max(0, l.dying - day) + 1 : 0).num("tired", here.age(me) >= 45 || l.dying ? 1 : 0).num("returns", l.returns ? 1 : 0).num("back", l.back).str("word", l.word).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_between(int id) {  // what the player and this person could be to each other
  if (!okP(id) || view != R->playerTown()) return done("null"); const Person& p = T->people()[static_cast<size_t>(id)]; const Id me = T->player(); const Person& you = T->people()[static_cast<size_t>(me)]; const Id shop = T->playerShop(); const bool kid = T->playersChild(id); const int a = T->age(p);
  return done(Obj().num("mate", you.partner == id ? 1 : 0).num("bond", int(you.partner == id ? you.bond : Bond::None)).num("free", you.partner < 0 && R->loveTown() < 0 && a >= 18 && T->age(you) >= 18 && !p.visitor ? 1 : 0).num("hire", shop >= 0 && p.business != shop && a >= 14 && !p.visitor ? 1 : 0).num("staff", shop >= 0 && p.business == shop ? 1 : 0).num("kid", kid ? 1 : 0).num("baby", kid && a < 1 ? 1 : 0).num("teach", kid && a >= 7 ? 1 : 0).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_offer(int place) {  // what it would take to live or trade here
  if (!okL(place) || view != R->playerTown()) return done("null"); const Place& p = T->places()[static_cast<size_t>(place)]; Obj o; if (p.kind == PlaceKind::House) return done(o.num("house", 1).num("mine", T->playerHome() == place ? 1 : 0).num("own", T->hearth().bought ? 1 : 0).num("yours", p.yours ? 1 : 0).num("empty", p.household < 0 && p.usable() ? 1 : 0).num("rent", T->homeRent(place)).num("price", T->homePrice(place)).raw("noRent", q(T->whyNoHome(place, false))).raw("noBuy", q(T->whyNoHome(place, true))).end());
  if (p.business < 0) return done("null"); const Business& b = T->businesses()[static_cast<size_t>(p.business)]; if (b.civic) return done("null"); return done(o.num("house", 0).num("mine", b.owner == T->player() ? 1 : 0).num("open", b.open ? 1 : 0).num("price", T->shopPrice(b.id)).num("have", T->playerShop() >= 0 ? 1 : 0).num("take", b.incomeAvg).num("box", b.coin).num("bad", int(b.troubledWeeks)).num("slots", int(b.slots)).num("staff", static_cast<int>(b.staff.size())).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_life(int what, int a, int b) {
  const bool here = view == R->playerTown(); if (R->depths().inside >= 0) return done(result({false, "Not from in here."})); if (!here && what != 15 && what != 16) return done(result({false, "You are not there."})); Town& t = home(); DeedResult r{true, ""};
  switch (what) {
    case 0: case 1: r = R->takeHome(a, what == 1); break;   case 2: r = t.leaveHome(); break;   case 3: r = t.sleepAtHome(); break;   case 4: r = t.workShift(); break;   case 5: r = t.quitWork(); break;
    case 6: t.setRegularHours(a != 0); break;   case 7: r = okL(a) && T->places()[static_cast<size_t>(a)].business >= 0 ? t.buyShop(T->places()[static_cast<size_t>(a)].business) : DeedResult{false, "There is nothing to buy."}; break;   case 8: r = t.shopMoney(clampi(a, -100000, 100000)); break;
    case 9: r = t.offerWork(a); break;   case 10: r = t.dismiss(a); break;   case 11: r = R->suit(static_cast<Suit>(clampi(b, 0, 3)), a); break;   case 12: t.setHopes(a != 0); break;   case 13: r = t.adopt(); break;   case 14: r = t.teach(a); break;
    case 15: r = R->nameHeir(a); break;   case 16: r = R->handOver(a); break;   case 18: R->setPlayerFolk(static_cast<Folk>(clampi(a, 0, static_cast<int>(Folk::Count) - 1))); break;   default: R->setPlayerBody(a != 0); break;
  }
  R->sync(); return done(result(r));
}
EMSCRIPTEN_KEEPALIVE const char* hz_returns(int on) { return done(result(R->setReturns(on != 0))); }
EMSCRIPTEN_KEEPALIVE int hz_name_child(int id, const char* given) { return okP(id) && view == R->playerTown() && home().nameChild(id, given) ? 1 : 0; }

// ---------- the region
EMSCRIPTEN_KEEPALIVE const char* hz_region() {
  const RegionMap& m = R->map(); std::string land, high, flow; for (size_t i = 0; i < m.land.size(); ++i) { land += static_cast<char>('a' + static_cast<int>(m.land[i])); high += static_cast<char>('0' + m.height[i] / 4); flow += static_cast<char>('0' + std::min(60, m.flow[i] / 4)); }
  Arr sites, roads; for (const Site& s : R->sites()) sites.add("[" + q(s.name) + "," + n(int(s.kind)) + "," + n(int(s.living)) + "," + n(s.x) + "," + n(s.y) + "]");
  for (const Road& r : R->roads()) { Arr c; for (int32_t x : r.cells) c.add(n(int(x))); roads.add("[" + n(int(r.a)) + "," + n(int(r.b)) + "," + n(r.km) + "," + c.end() + "]"); }
  const History& past = R->history(); Arr marks, ways; for (const Mark& k : past.marks) marks.add("[" + n(int(k.kind)) + "," + q(k.name) + "," + n(int(k.x)) + "," + n(int(k.y)) + "," + n(int(k.event)) + "]"); for (const std::string& w : past.roads) ways.add(q(w));
  Arr sights; for (const Landmark& m : R->landmarks()) if (m.id >= static_cast<int>(past.marks.size())) sights.add("[" + n(int(m.kind)) + "," + q(m.name) + "," + n(int(m.x)) + "," + n(int(m.y)) + "," + n(int(m.town)) + "," + n(int(m.reach)) + "," + n(m.ruined ? 1 : 0) + "," + n(int(m.look)) + "]");
  return done(Obj().raw("sights", sights.end()).raw("marks", marks.end()).raw("ways", ways.end()).str("name", R->name()).num("n", m.n).raw("land", "\"" + land + "\"").raw("high", q(high)).raw("flow", q(flow)).raw("sites", sites.end()).raw("roads", roads.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_country() {  // what changes from hour to hour
  Arr ruler; for (int16_t f : R->powers().ruler) ruler.add(n(int(f)));
  Arr sites, shut; int pop = 0, k[5] = {}; for (int i = 0; i < R->size(); ++i) { TownStats s = R->town(i).stats(); pop += s.population + s.away; sites.add("[" + n(s.population) + "," + n(s.visitors) + "," + n(s.away) + "," + n(s.avgMood) + "," + n(s.avgFood) + "," + n(s.foodDays) + "," + n(R->town(i).price(Good::Bread)) + "]"); }
  for (const Road& r : R->roads()) shut.add(n(std::max(0, r.closedUntil - static_cast<int>(R->now() / kDay))));
  Arr lost; for (const Missing& m : R->depths().missing) if (m.found && m.until > 0) lost.add(n(int(m.delve)));
  for (const Journey& j : R->journeys()) if (j.stage != Stage::There) ++k[static_cast<int>(j.errand)];
  return done(Obj().num("pop", pop).num("carts", k[1]).num("kin", k[2]).num("market", k[3]).num("moving", k[4]).num("me", R->playerTown()).raw("ruler", ruler.end()).num("crown", int(R->powers().crown)).raw("sites", sites.end()).raw("shut", shut.end()).raw("lost", lost.end()).end());
}
// id, x, y, errand, people
EMSCRIPTEN_KEEPALIVE float* hz_traffic(double t) {
  pos.clear(); pos.push_back(0); for (const Journey& j : R->journeys()) { if (j.stage == Stage::There) continue; Vec2 v = R->where(j, t); for (float f : {static_cast<float>(j.id), v.x, v.y, static_cast<float>(j.errand), static_cast<float>(j.party.size())}) pos.push_back(f); }
  pos[0] = static_cast<float>((pos.size() - 1) / 5); return pos.data();
}
EMSCRIPTEN_KEEPALIVE const char* hz_journey(int id) {
  for (const Journey& j : R->journeys()) if (j.id == id) {
    const Town& f = R->town(j.from); Arr who, cargo; float qty[kGoods] = {}; for (Id p : j.party) who.add("[" + n(p) + "," + q(f.fullName(p)) + "," + q(std::to_string(f.age(f.people()[static_cast<size_t>(p)])) + ", " + f.jobTitle(f.people()[static_cast<size_t>(p)])) + "]");
    for (const Lot& l : j.cargo) qty[static_cast<int>(l.good)] += l.qty; for (int g = 0; g < kGoods; ++g) if (qty[g] >= 0.5f) cargo.add("[" + q(goodInfo(static_cast<Good>(g)).name) + "," + n(static_cast<int>(qty[g] + 0.5f)) + "]");
    std::string host; if (j.host) { Spot s = locate(j.host); if (s.town >= 0) host = R->town(s.town).fullName(s.id); }
    return done(Obj().num("id", j.id).num("e", int(j.errand)).num("stage", int(j.stage)).num("from", int(j.from)).num("to", int(j.to)).str("host", host).num("left", static_cast<int>(std::max<Minute>(0, (j.stage == Stage::There ? j.leaveT : j.arriveT) - R->now()))).raw("who", who.end()).raw("cargo", cargo.end()).end());
  }
  return done("null");
}
EMSCRIPTEN_KEEPALIVE const char* hz_site(int i) {
  if (i < 0 || i >= R->size()) return done("null"); const Town& t = R->town(i); TownStats s = t.stats(); Arr in, ex, on;
  for (int dir = 0; dir < 2; ++dir) { std::vector<std::pair<float, std::string>> l; for (int g = 0; g < kGoods; ++g) { float all = 0, best = 0; int who = -1; for (int o = 0; o < R->size(); ++o) { if (o == i) continue; float v = dir ? R->traded(i, o, static_cast<Good>(g)) : R->traded(o, i, static_cast<Good>(g)); all += v; if (v > best) { best = v; who = o; } } if (all >= 1) l.push_back({all * goodInfo(static_cast<Good>(g)).base, "[" + q(goodInfo(static_cast<Good>(g)).name) + "," + n(static_cast<int>(all + 0.5f)) + "," + n(who) + "]"}); }
    std::stable_sort(l.begin(), l.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); for (size_t k = 0; k < l.size() && k < 6; ++k) (dir ? ex : in).add(l[k].second); }
  for (const Journey& j : R->journeys()) if ((j.from == i || j.to == i) && j.stage != Stage::There) on.add("[" + n(int(j.id)) + "," + n(int(j.errand)) + "," + n(int(j.from)) + "," + n(int(j.to)) + "," + n(int(j.stage)) + "," + q(R->town(j.from).fullName(j.party[0])) + "]");
  Arr grip; for (const Power& p : R->powers().list) grip.add("[" + n(p.hold[static_cast<size_t>(i)]) + "," + n(t.opinion(static_cast<int>(&p - R->powers().list.data()))) + "]");
  const int m = i == R->playerTown() ? 0 : R->travelMinutes(i); int homes = 0, shops = 0; for (const Place& p : t.places()) homes += p.kind == PlaceKind::House && p.built; for (const Business& b : t.businesses()) shops += b.open;
  return done(Obj().num("i", i).raw("grip", grip.end()).num("pocket", int(R->powers().pocket[static_cast<size_t>(i)])).num("walk", m).num("pop", s.population).num("kids", s.children).num("visitors", s.visitors).num("away", s.away).num("homes", homes).num("shops", shops).num("mood", s.avgMood).num("fed", s.avgFood).num("bread", t.price(Good::Bread)).num("idle", s.jobless).str("mayor", t.mayor() >= 0 ? t.fullName(t.mayor()) : "").num("mayorId", t.mayor()).raw("in", in.end()).raw("out", ex.end()).raw("on", on.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_region_news(int max) {
  Arr a; for (const RegionNews& r : R->news(max)) { const Town& t = R->town(r.town); const Event* e = t.findEvent(r.event); if (!e) continue; const Id by = blamedFor(r.town, *e); const bool secret = by != e->a;
    a.add("[" + n(int(e->id)) + "," + q(when(e->t)) + "," + q(secret ? t.describe(*e, by) : t.describe(*e)) + "," + n(secret ? by : e->a >= 0 ? e->a : e->b) + "," + n(r.town) + "]"); }
  return done(a.end());
}
// ---------- power
static std::string soulLink(int32_t s) { if (s == kPlayerSoul) return "[-1,-1," + q("You") + "]"; const Spot at = locate(s); return at.town < 0 ? "null" : "[" + n(at.id) + "," + n(at.town) + "," + q(R->town(at.town).fullName(at.id)) + "]"; }
static int taskId(const Task& t) { if (t.kind != TaskKind::None && t.soul >= 0) for (const Person& p : R->town(t.town).people()) if (p.soul == t.soul) return p.id; return -1; }
EMSCRIPTEN_KEEPALIVE const char* hz_powers() {
  const Powers& w = R->powers(); Arr l; for (size_t i = 0; i < w.list.size(); ++i) { const Power& p = w.list[i]; int towns = 0; for (int16_t r : w.ruler) towns += r == static_cast<int>(i); l.add(Obj().num("id", int(i)).str("name", p.name).num("kind", int(p.kind)).str("what", powerKindName(p.kind)).num("on", p.standing ? 1 : 0).num("members", int(p.members)).num("towns", towns).num("regard", w.regard[i]).raw("lead", soulLink(p.lead)).end()); }
  return done(Obj().raw("list", l.end()).num("mine", int(w.mine)).num("rank", int(w.rank)).str("rankName", w.mine >= 0 ? rankName(w.list[static_cast<size_t>(w.mine)].kind, w.rank) : "").num("favour", w.favour).num("crown", int(w.crown)).raw("lord", w.lord == -1 ? std::string("null") : soulLink(w.lord)).str("task", R->taskText()).num("due", std::max(0, w.task.due - static_cast<int>(R->now() / kDay))).num("taskTown", int(w.task.town)).num("taskSoul", taskId(w.task)).num("taskPlace", w.task.kind == TaskKind::Steal ? int(w.task.place) : -1).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_power(int i) {
  const Powers& w = R->powers(); if (i < 0 || i >= static_cast<int>(w.list.size())) return done("null"); const Power& p = w.list[static_cast<size_t>(i)]; const History& h = R->history(); const bool inside = w.mine == i; const int32_t day = static_cast<int32_t>(R->now() / kDay);
  Arr grip, stance, log, plots, who, held; for (int t = 0; t < R->size(); ++t) grip.add("[" + n(p.hold[static_cast<size_t>(t)]) + "," + n(R->town(t).opinion(i)) + "," + n(w.ruler[static_cast<size_t>(t)] == i ? 1 : 0) + "]");
  for (size_t o = 0; o < w.list.size(); ++o) if (static_cast<int>(o) != i && w.list[o].standing) stance.add("[" + n(int(o)) + "," + q(w.list[o].name) + "," + n(p.stance[o]) + "]");
  int k = 0; for (size_t e = w.log.size(); e-- > 0 && k < 30;) { const Deedlog& l = w.log[e]; if (l.by != i && !(l.foe == i && l.open)) continue; if (!l.open && !inside) continue; ++k; log.add("[" + n(int(day - l.day)) + "," + q(l.text) + "," + n(l.open ? 1 : 0) + "," + n(int(l.town)) + "]"); }
  if (inside && w.rank >= Captain) for (const Scheme& s : w.schemes) if (s.by == i) plots.add("[" + n(int(s.id)) + "," + q(plotName(s.plot)) + "," + n(int(s.town)) + "," + q(s.foe >= 0 ? w.list[static_cast<size_t>(s.foe)].name : "") + "," + n(std::max(0, int(s.due - day))) + "," + n(s.betrayed ? 1 : 0) + "]");
  struct M { int rank, town; Id id; }; std::vector<M> m; for (int t = 0; t < R->size(); ++t) for (const Person& x : R->town(t).people()) if (x.alive && !x.player && x.faction == i && ((x.inTown && !x.visitor) || x.away)) m.push_back({int(x.rank), t, x.id});
  std::stable_sort(m.begin(), m.end(), [](const M& a, const M& b) { return a.rank > b.rank; }); k = 0; for (const M& x : m) if (k++ < 80) { const Town& t = R->town(x.town); who.add("[" + n(x.id) + "," + n(x.town) + "," + q(t.fullName(x.id)) + "," + q(std::string(1, static_cast<char>(rankName(p.kind, x.rank)[0] - 32)) + (rankName(p.kind, x.rank) + 1) + ", " + siteOf(x.town)) + "]"); }
  return done(Obj().num("id", i).str("name", p.name).str("what", powerKindName(p.kind)).num("kind", int(p.kind)).num("on", p.standing ? 1 : 0).num("since", int(p.since)).num("house", int(p.house)).num("mark", int(p.mark)).str("hide", p.mark >= 0 ? h.marks[static_cast<size_t>(p.mark)].name : "").num("members", int(p.members)).num("coin", inside ? p.coin : -1.0f).num("regard", w.regard[static_cast<size_t>(i)]).raw("lead", soulLink(p.lead)).num("crown", w.crown == i ? 1 : 0).raw("grip", grip.end()).raw("stance", stance.end()).raw("log", log.end()).raw("plots", plots.end()).raw("who", who.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_can(int plot, int town, int foe) { Order o; o.plot = static_cast<Plot>(clampi(plot, 0, kPlots - 1)); o.town = clampi(town, 0, R->size() - 1); o.foe = foe; return done(Obj().str("no", R->chance(o)).num("cost", R->cost(o)).str("name", plotName(o.plot)).end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_order(int plot, int town, int foe) { Order o; o.plot = static_cast<Plot>(clampi(plot, 0, kPlots - 1)); o.town = clampi(town, 0, R->size() - 1); o.foe = foe; return done(result(R->order(o))); }
EMSCRIPTEN_KEEPALIVE const char* hz_join(int id) { if (view != R->playerTown() || !okP(id)) return done(result({false, "You are not there."})); return done(result(R->askToJoin(id))); }
EMSCRIPTEN_KEEPALIVE const char* hz_job(int id) { if (view != R->playerTown() || !okP(id)) return done(result({false, "You are not there."})); return done(result(R->askTask(id))); }
EMSCRIPTEN_KEEPALIVE const char* hz_leave() { return done(result(R->leavePower())); }
EMSCRIPTEN_KEEPALIVE const char* hz_challenge() { return done(result(R->challenge())); }
EMSCRIPTEN_KEEPALIVE const char* hz_betray(int scheme) { return done(result(R->betray(scheme))); }
// ---------- making things
static std::vector<int32_t> idList(const char* l) { std::vector<int32_t> v; int x = 0; bool any = false; for (const char* p = l; ; ++p) { if (*p >= '0' && *p <= '9' && x < 100000000) { x = x * 10 + (*p - '0'); any = true; } else { if (any && v.size() < 12) v.push_back(x); x = 0; any = false; if (!*p) break; } } return v; }
static std::string bestSkill(BizKind k) { return n(home().people()[static_cast<size_t>(home().player())].skill[static_cast<int>(k)]); }
// everything the workbench shows: what is carried, what can be done here with what is on the table, what grows nearby, what is for sale
EMSCRIPTEN_KEEPALIVE const char* hz_bench(const char* table) {
  const Craft& w = R->craft(); const int32_t day = static_cast<int32_t>(R->now() / kDay); const std::vector<int32_t> on = idList(table); const bool in = R->depths().inside >= 0; Obj o; Arr things;
  for (const Thing& t : w.things) { const Matter m = matterOf(t, day); const bool salve = !finished(t.form) && !edible(t) && (t.form == Form::Paste || t.form == Form::Powder) && m.heal > 0.08f; const char* use = wielded(t.form) ? (w.wield == t.id ? "Put it away" : "Take it in hand") : worn(t.form) ? (w.wear == t.id ? "Take it off" : "Put it on") : t.form == Form::Candle ? (in ? "Light it" : "") : t.form == Form::Flute ? "Play it" : edible(t) ? (t.form == Form::Liquid ? "Drink it" : "Eat it") : salve ? "Rub it in" : "";
    things.add("[" + n(t.id) + "," + q(thingName(t, day)) + "," + n(t.count) + "," + n(static_cast<int>(t.form)) + "," + n(static_cast<int>(thingColour(t, day))) + "," + q(thingText(t, day)) + "," + q(use) + "," + n(std::floor(R->offerFor(t.id))) + "," + n(finished(t.form) || edible(t) ? 1 : 0) + "," + n(w.wield == t.id || w.wear == t.id ? 1 : 0) + "," + q(t.how) + "," + n(static_cast<int>(t.parts[0].stuff)) + "," + n(t.name.empty() ? 0 : 1) + "]"); }
  o.raw("things", things.end()); Arr verbs; for (int v = 0; v < kVerbs; ++v) { const Verb k = static_cast<Verb>(v); Arr sh; for (Form f : shapesFor(k)) sh.add("[" + n(static_cast<int>(f)) + "," + q(formName(f)) + "]"); verbs.add("[" + n(v) + "," + q(verbName(k)) + "," + q(R->whyNotMake(k, on)) + "," + n(R->toll(k)) + "," + sh.end() + "]"); } o.raw("verbs", verbs.end());
  Arr grounds; for (int g = 0; !in && g < static_cast<int>(Ground::Count); ++g) { Arr l; for (const Growing& x : R->growing(static_cast<Ground>(g))) l.add("[" + n(static_cast<int>(x.stuff)) + "," + q(stuffName(x.stuff)) + "," + n(x.plenty) + "," + n(static_cast<int>(matterOf(x.stuff).colour)) + "]"); grounds.add(l.end()); } o.raw("grounds", grounds.end());
  const std::string shut = R->shopRefusal(); Arr sale; for (const Offer& x : R->offers()) sale.add("[" + n(static_cast<int>(x.stuff)) + "," + q(stuffName(x.stuff)) + "," + n(x.price) + "," + n(static_cast<int>(matterOf(x.stuff).colour)) + "]"); o.raw("sale", sale.end()).str("shut", shut); const Person& me = home().people()[static_cast<size_t>(home().player())]; o.str("shop", shut.empty() ? home().places()[static_cast<size_t>(me.act.place)].name : "").num("coin", home().households()[static_cast<size_t>(me.household)].coin);
  Arr book; for (size_t i = w.book.size(); i-- > 0;) book.add("[" + q(w.book[i].name) + "," + q(w.book[i].how) + "," + n(w.book[i].times) + "]"); o.raw("book", book.end());
  Arr rare; for (const Landmark& l : R->landmarks()) { const Stuff s = Region::gleaning(l.kind); if (s == Stuff::Count || !l.seen) continue; const int32_t last = static_cast<size_t>(l.id) < w.picked.size() ? w.picked[static_cast<size_t>(l.id)] : -1; rare.add("[" + n(l.id) + "," + q(l.name) + "," + q(stuffName(s)) + "," + n(last < 0 ? 0 : std::max(0, kDaysPerSeason - (day - last))) + "]"); } o.raw("rare", rare.end());
  o.raw("skill", "[" + bestSkill(BizKind::Bakery) + "," + bestSkill(BizKind::Apothecary) + "," + bestSkill(BizKind::Smithy) + "," + bestSkill(BizKind::Carpenter) + "," + bestSkill(BizKind::Weaver) + "," + bestSkill(BizKind::Tailor) + "," + bestSkill(BizKind::Builder) + "," + n(w.forage) + "]"); return done(o.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_make(int v, const char* table, int shape, int heat) { const size_t n0 = R->craft().things.size(); const int32_t next = R->craft().next; const DeedResult r = R->make(static_cast<Verb>(clampi(v, 0, kVerbs - 1)), idList(table), static_cast<Form>(clampi(shape, 0, static_cast<int>(Form::Count) - 1)), static_cast<Heat>(clampi(heat, 0, 2))); (void)n0; return done(Obj().num("ok", r.ok ? 1 : 0).str("text", r.text).num("made", R->craft().find(next) ? next : -1).end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_gather(int g, int stuff) { return done(result(R->gather(static_cast<Ground>(clampi(g, 0, 3)), static_cast<Stuff>(clampi(stuff, 0, kStuffs))))); }
EMSCRIPTEN_KEEPALIVE const char* hz_thing(int what, int id, int a) {  // buy, sell, use, give, leave behind
  if ((what < 2 || what == 3) && view != R->playerTown()) return done(result({false, "You are not there."}));
  switch (what) { case 0: return done(result(R->buyStuff(static_cast<Stuff>(clampi(id, 0, kStuffs - 1)), a))); case 1: return done(result(R->sellThing(id))); case 2: return done(result(R->useThing(id))); case 3: return done(result(okP(a) ? R->giveThing(id, a) : DeedResult{false, "There is nobody there."})); default: return done(result(R->dropThing(id))); }
}
EMSCRIPTEN_KEEPALIVE const char* hz_call_it(int id, const char* name) { return done(result(R->nameThing(id, name))); }
// ---------- raising a house
EMSCRIPTEN_KEEPALIVE const char* hz_plot(int place) {
  if (!okL(place) || view != R->playerTown()) return done("null"); const Place& p = T->places()[static_cast<size_t>(place)]; const int i = R->houseAt(view, place); if (p.kind != PlaceKind::House || (i < 0 && p.built) || (i >= 0 && !p.yours)) return done("null"); Obj o; o.num("w", p.tw * 2).num("d", p.th * 2);
  if (i < 0) return done(o.num("mine", 0).num("price", R->plotPrice(place)).str("no", R->whyNoPlot(place)).end());
  const Dwelling& h = R->homestead().houses[static_cast<size_t>(i)]; const auto rooms = [](const std::vector<Chamber>& l) { Arr a; for (Chamber c : l) a.add(n(static_cast<int>(c))); return a.end(); };
  Arr needs, walls, roofs, names, log, shown; for (int k = 0; k < 3; ++k) needs.add("[" + n(R->houseNeeds(i, static_cast<Need>(k))) + "," + n(h.have[k]) + "," + n(R->haulPrice(i, static_cast<Need>(k))) + "," + q(k == 0 ? stuffName(h.plan.walls) : k == 1 ? stuffName(h.plan.roof) : "timber") + "]");
  const auto choices = [](Need need, Arr& a) { for (Stuff s : Region::buildingStuff(need)) { const Matter& m = matterOf(s); a.add("[" + n(static_cast<int>(s)) + "," + q(stuffName(s)) + "," + n(static_cast<int>(m.colour)) + "," + n(s == Stuff::Clay ? 0.0f : m.burn) + "," + n(m.hard) + "," + n(rareStuff(s) ? 1 : 0) + "]"); } }; choices(Need::Walls, walls); choices(Need::Roof, roofs);
  for (int c = 0; c < kChambers; ++c) names.add(q(chamberName(static_cast<Chamber>(c)))); for (size_t k = h.diary.size(); k-- > 0 && h.diary.size() - k <= 6;) log.add(q(h.diary[k])); const int32_t day = static_cast<int32_t>(R->now() / kDay); for (const Thing& t : h.shown) shown.add("[" + q(thingName(t, day)) + "," + n(static_cast<int>(t.form)) + "," + n(static_cast<int>(thingColour(t, day))) + "," + n(static_cast<int>(t.parts[0].stuff)) + "]");
  Arr can; for (const Thing& t : R->craft().things) if (finished(t.form)) can.add("[" + n(t.id) + "," + q(thingName(t, day)) + "," + n(static_cast<int>(t.form)) + "," + n(static_cast<int>(thingColour(t, day))) + "," + n(static_cast<int>(t.parts[0].stuff)) + "]");
  return done(o.num("mine", 1).num("done", h.done ? 1 : 0).num("most", R->roomsAcross(place)).raw("ground", rooms(h.plan.ground)).raw("upper", rooms(h.plan.upper)).num("cellar", h.plan.cellar ? 1 : 0).num("walls", static_cast<int>(h.plan.walls)).num("roof", static_cast<int>(h.plan.roof)).raw("needs", needs.end()).num("hours", R->houseHours(i)).num("work", h.work).num("stage", static_cast<int>(R->houseStage(i))).num("hands", int(h.hands)).str("no", R->whyNotBuild(place)).num("left", h.shiftDay == T->today() ? std::max(0, 2 - h.shifts) : 2).num("burns", p.built ? p.burns : Region::houseBurns(h.plan)).num("grade", p.grade).raw("wallsOf", walls.end()).raw("roofsOf", roofs.end()).raw("rooms", names.end()).raw("log", log.end()).raw("shown", shown.end()).raw("can", can.end()).num("coin", home().households()[static_cast<size_t>(home().people()[static_cast<size_t>(home().player())].household)].coin).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_plan(int place, const char* ground, const char* upper, int cellar, int walls, int roof) {
  if (!okL(place) || view != R->playerTown()) return done(result({false, "You are not there."})); const auto rooms = [](const char* s) { std::vector<Chamber> l; for (int32_t c : idList(s)) l.push_back(static_cast<Chamber>(clampi(c, 0, kChambers))); return l; }; Plan a; a.ground = rooms(ground); a.upper = rooms(upper); a.cellar = cellar != 0; a.walls = static_cast<Stuff>(clampi(walls, 0, kStuffs)); a.roof = static_cast<Stuff>(clampi(roof, 0, kStuffs)); return done(result(R->planHouse(place, a)));
}
EMSCRIPTEN_KEEPALIVE const char* hz_build(int what, int place, int a, int b) {
  if (!okL(place) || view != R->playerTown()) return done(result({false, "You are not there."})); const Need need = static_cast<Need>(clampi(a, 0, 2));
  switch (what) { case 0: return done(result(R->buyPlot(place))); case 1: return done(result(R->bringStuff(place, need))); case 2: return done(result(R->haulStuff(place, need))); case 3: return done(result(R->buildShift(place))); case 4: return done(result(R->hireHands(place, a))); case 5: return done(result(R->changeRoom(place, a >= 10, a % 10, static_cast<Chamber>(clampi(b, 0, kChambers - 1))))); case 6: return done(result(R->showThing(place, a))); default: return done(result(R->takeDown(place, a))); }
}
// ---------- a settlement of one's own
EMSCRIPTEN_KEEPALIVE const char* hz_ground(double x, double y) {  // what it would be to start one there
  const Vec2 c{static_cast<float>(x), static_cast<float>(y)}; const int k = R->map().n; if (!(c.x >= 0 && c.y >= 0 && c.x < static_cast<float>(k) && c.y < static_cast<float>(k))) return done("null"); const std::string no = R->whyNotFound(c); Arr l; if (no.empty()) for (Living v : R->livingsAt(c)) l.add(n(static_cast<int>(v)));
  return done(Obj().num("land", static_cast<int>(R->map().at(static_cast<int>(c.x), static_cast<int>(c.y)))).str("no", no).str("text", R->groundText(c)).num("walk", R->foundMinutes(c)).raw("living", l.end()).num("coin", home().households()[static_cast<size_t>(home().people()[static_cast<size_t>(home().player())].household)].coin).num("out", R->playerOutside() ? 1 : 0).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_found(double x, double y, const char* name, int living) { DeedResult r = R->found({static_cast<float>(x), static_cast<float>(y)}, name, static_cast<Living>(clampi(living, 0, 5))); if (r.ok) hz_view(R->playerTown()); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_colony(int i) {
  if (i < 0 || i >= static_cast<int>(R->realm().list.size())) return done("null"); const Colony& w = R->realm().list[static_cast<size_t>(i)]; const Town& t = R->town(w.town); const Person& me = home().people()[static_cast<size_t>(home().player())];
  Arr can, log; for (Id p : R->couldRaise(i)) can.add("[" + n(p) + "," + n(static_cast<int>(t.places()[static_cast<size_t>(p)].kind)) + "," + n(R->raiseHours(w, p)) + "," + n(R->raiseCost(w, p)) + "]"); for (size_t k = w.diary.size(); k-- > 0;) log.add(q(w.diary[k]));
  int people = 0, homes = 0, empty = 0, shops = 0, hands = 0; for (const Person& p : t.people()) if (p.alive && p.inTown && !p.visitor && !p.player) { ++people; hands += p.act.kind == Act::Build; } for (const Place& p : t.places()) if (p.built && !p.outdoor) { if (p.kind == PlaceKind::House) { ++homes; empty += p.household < 0 && !p.yours; } else ++shops; }
  return done(Obj().num("i", i).num("town", int(w.town)).str("name", t.name()).str("stage", colonyStage(w.stage)).num("st", int(w.stage)).num("led", w.led ? 1 : 0).num("tax", int(w.tax)).num("open", w.open ? 1 : 0).num("pot", w.pot ? 1 : 0).num("word", w.word).num("days", static_cast<int>(R->now() / kDay) - w.begun).num("people", people).num("homes", homes).num("empty", empty).num("shops", shops).num("canvas", R->underCanvas(w.town)).num("coming", R->journeysTo(w.town)).num("chest", t.treasury()).num("project", w.project).num("kind", w.project >= 0 ? static_cast<int>(t.places()[static_cast<size_t>(w.project)].kind) : -1).num("hours", w.hours).num("work", std::min(w.hours, w.done + t.laid())).num("hired", w.hired).num("hands", hands).num("hungry", w.hungry).num("think", R->regardIn(w)).num("here", R->playerTown() == w.town && !R->playerOutside() ? 1 : 0).num("left", w.shiftDay == t.today() ? std::max(0, 2 - w.shifts) : 2).num("coin", home().households()[static_cast<size_t>(me.household)].coin).num("kin", static_cast<int>(home().households()[static_cast<size_t>(me.household)].members.size()) - 1).num("walk", R->playerTown() == w.town ? 0 : R->minutesBetween(R->playerTown(), w.town)).str("leader", t.mayor() >= 0 ? t.fullName(t.mayor()) : "").raw("can", can.end()).raw("log", log.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_crown() {
  const Strife& w = R->strife(); Arr words, lean, gone, pew; const int32_t day = static_cast<int32_t>(R->now() / kDay); int k = 0;
  for (size_t i = w.words.size(); i-- > 0 && k < 24; ++k) words.add("[" + n(int(day - w.words[i].day)) + "," + n(int(w.words[i].town)) + "," + q(w.words[i].text) + "]");
  for (int t = 0; t < R->size(); ++t) lean.add(n(R->crownLean(t)));
  for (const Soldier& s : w.gone) gone.add("[" + n(int(s.who)) + "," + q(R->town(s.town).fullName(s.who)) + "," + n(int(s.town)) + "," + q(bannerName(s.banner)) + "," + n(int(day - s.since)) + "]");
  for (int16_t f : w.pew) pew.add(n(int(f)));
  return done(Obj().num("reign", int(w.reign)).num("heir", int(w.heir)).num("queen", w.queen).num("heat", w.heat).num("a", w.arms[0]).num("b", w.arms[1]).num("dead", int(w.dead)).num("home", int(w.home)).num("spoke", w.spoke == day ? 1 : 0).num("ra", w.regard[0]).num("rb", w.regard[1])
    .str("name", lore::kQueen).str("land", lore::kLand).str("A", causeName(0)).str("B", causeName(1)).raw("words", words.end()).raw("lean", lean.end()).raw("gone", gone.end()).raw("pew", pew.end()).end());
}
// ---------- the war, when it comes
EMSCRIPTEN_KEEPALIVE const char* hz_war() {
  const Campaign& w = R->campaign(); Arr hosts, holds, deeds; const int t = R->playerTown(); const double at = static_cast<double>(R->now());
  for (const Host& h : w.hosts) { const Vec2 v = R->where(h, at); hosts.add("[" + n(int(h.side)) + "," + q(h.captain) + "," + n(h.men) + "," + n(int(h.doing)) + "," + n(int(h.at)) + "," + n(int(h.to)) + "," + n(v.x) + "," + n(v.y) + "," + q(R->hostText(h.side)) + "," + n(h.regard) + "]"); }
  for (int i = 0; i < R->size(); ++i) { const Hold h = w.hold(i); const Clash* c = w.clash(i); holds.add("[" + n(int(h.banner)) + "," + n(int(h.by)) + "," + n(h.shut ? 1 : 0) + "," + n(h.walls) + "," + n(h.nerve) + "," + n(h.dead) + "," + q(R->warText(i)) + "," + n(c ? R->battleOdds(i) : -1.0f) + "," + n(c ? int(c->side) : -1) + "," + n(c && c->storm ? 1 : 0) + "]"); }
  for (WarDeed k : R->warDeeds()) deeds.add("[" + n(static_cast<int>(k)) + "," + q(warDeedName(k)) + "," + q(R->warRefusal(k)) + "]");
  return done(Obj().num("on", R->strife().reign == Reign::War ? 1 : 0).num("me", t).str("A", causeName(0)).str("B", causeName(1)).num("sworn", int(w.sworn)).str("rank", warRank(w.rank)).num("battles", w.battles).num("saved", w.saved).num("folk", w.folk).num("fought", w.fought).raw("hosts", hosts.end()).raw("holds", holds.end()).raw("deeds", deeds.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_war_do(int k) { const int was = R->playerTown(); const DeedResult r = R->warDeed(static_cast<WarDeed>(clampi(k, 0, kWarDeeds - 1))); R->sync(); if (R->playerTown() != was) hz_view(R->playerTown()); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_standup(int what) { return done(result(R->speakFor(static_cast<Cause>(clampi(what, 0, 2))))); }
EMSCRIPTEN_KEEPALIVE const char* hz_fund(int what, int coin) { return done(result(R->fund(static_cast<Cause>(clampi(what, 0, 2)), coin))); }
EMSCRIPTEN_KEEPALIVE const char* hz_lead(int what, int i, int a, int b) {
  DeedResult r; const auto& l = R->realm().list; if (i < 0 || i >= static_cast<int>(l.size())) return done(result({false, "There is no such place."})); const Colony& w = l[static_cast<size_t>(i)];
  switch (what) { case 0: r = R->playerTown() == w.town ? R->raiseNext(a) : DeedResult{false, "Go there and tell them yourself."}; break; case 1: r = R->playerTown() == w.town ? R->lendHand() : DeedResult{false, "You are not there."}; break; case 2: r = R->setLaw(i, a == 0 ? b : int(w.tax), a == 1 ? b != 0 : w.open, a == 2 ? b != 0 : w.pot); break; case 3: r = R->playerTown() == w.town ? R->chest(a) : DeedResult{false, "You are not there."}; break; case 4: r = R->callSettlers(i); break; case 5: r = okP(a) && view == R->playerTown() ? R->invite(i, a) : DeedResult{false, "There is nobody there."}; break; default: r = R->bringFamily(i); if (r.ok) hz_view(R->playerTown()); break; }
  R->sync(); return done(result(r));
}
// ---------- the past
EMSCRIPTEN_KEEPALIVE int hz_past_size() { return static_cast<int>(R->history().events.size()); }
EMSCRIPTEN_KEEPALIVE const char* hz_past() {
  const History& h = R->history(); Arr ev, pl; for (const Past& e : h.events) ev.add("[" + n(int(e.id)) + "," + n(int(e.year)) + "," + n(int(e.weight)) + "," + n(int(e.place)) + "," + n(int(e.house)) + "," + n(int(e.rival)) + "," + q(h.tell(e)) + "]");
  for (const OldPlace& p : h.places) pl.add("[" + q(p.name) + "," + n(int(p.founded)) + "," + n(int(p.lost)) + "]");
  return done(Obj().num("from", h.from).num("to", h.to).num("known", static_cast<int>(h.figures.size())).raw("ev", ev.end()).raw("places", pl.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_past_event(int id) {
  const History& h = R->history(); if (id < 0 || id >= static_cast<int>(h.events.size())) return done("null"); const Past& e = h.events[static_cast<size_t>(id)];
  auto link = [&](const Past& x) { return "[" + n(int(x.id)) + "," + n(int(x.year)) + "," + q(h.tell(x)) + "]"; };
  Arr said, who, led; const std::string plain = h.tell(e);
  if (e.kind != PastKind::Recent) for (int side : {int(e.house), int(e.rival)}) if (side >= 0 && side < kHouses) { Teller t; t.house = side; t.place = -1; t.wobble = 1; const std::string s = h.tell(e, &t); if (s != plain && e.rival >= 0) said.add("[" + n(side) + "," + q(h.houses[static_cast<size_t>(side)].name) + "," + q(s) + "]"); }
  if (e.place >= 0 && e.place < R->size() && e.kind != PastKind::Recent && h.to - e.year > 60) for (uint64_t w = 1; w < 60; ++w) { Teller t; t.place = e.place; t.wobble = w; const std::string s = h.tell(e, &t); if (s.size() > plain.size() + 12) { said.add("[-1," + q("In the taverns of " + h.places[static_cast<size_t>(e.place)].name) + "," + q(s) + "]"); break; } }
  for (int32_t f : {e.who, e.foe}) if (f >= 0) { const Figure& g = h.figures[static_cast<size_t>(f)]; who.add("[" + n(int(f)) + "," + q(h.nameOf(f)) + "," + q(R->history().lived(g)) + "]"); }
  for (const Past& x : h.events) if (x.cause == id) led.add(link(x));
  std::string living; int tw = -1; Id pid = None; if (e.soul >= 0) { const Spot s = locate(e.soul); if (s.town >= 0) { tw = s.town; pid = s.id; living = R->town(tw).fullName(pid); } }
  return done(Obj().num("id", id).num("year", int(e.year)).str("title", h.whyIt(e)).str("text", plain).num("place", int(e.place)).str("where", e.place >= 0 ? h.places[static_cast<size_t>(e.place)].name : "").num("mark", int(e.mark)).num("road", e.kind == PastKind::RoadMade ? int(e.number) : -1).raw("cause", e.cause >= 0 ? link(h.events[static_cast<size_t>(e.cause)]) : "null").raw("led", led.end()).raw("said", said.end()).raw("who", who.end()).num("tw", tw).num("pid", pid).str("living", living).end());
}
static std::vector<int> livingOf() { std::vector<int> c(R->history().houses.size(), 0); for (int i = 0; i < R->size(); ++i) for (const Person& p : R->town(i).people()) if (p.alive && !p.player && p.house >= 0 && ((p.inTown && !p.visitor) || p.away)) ++c[static_cast<size_t>(p.house)]; return c; }
EMSCRIPTEN_KEEPALIVE const char* hz_houses() {
  const History& h = R->history(); const std::vector<int> c = livingOf(); Arr a; for (int i = 0; i < static_cast<int>(h.houses.size()); ++i) { const House& q_ = h.houses[static_cast<size_t>(i)]; if (q_.since == 0) continue; int f = 0; for (int o = 0; o < static_cast<int>(h.houses.size()); ++o) f += h.grudge(i, o) > 35; a.add("[" + n(i) + "," + q(q_.name) + "," + n(c[static_cast<size_t>(i)]) + "," + n(f) + "," + n(int(q_.since)) + "," + n(int(q_.gone)) + "," + n(q_.ruled ? 1 : 0) + "]"); }
  return done(a.end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_house(int i) {
  const History& h = R->history(); if (i < 0 || i >= static_cast<int>(h.houses.size())) return done("null"); const House& u = h.houses[static_cast<size_t>(i)]; Arr foes, ev, known, now; int count = 0;
  for (int o = 0; o < static_cast<int>(h.houses.size()); ++o) if (h.grudge(i, o) > 20) { const int32_t e = h.lastBetween(i, o); foes.add("[" + n(o) + "," + q(h.houses[static_cast<size_t>(o)].name) + "," + n(h.grudge(i, o)) + "," + q(e >= 0 ? h.whyIt(h.events[static_cast<size_t>(e)]) : "") + "," + n(int(e)) + "]"); }
  std::vector<int32_t> seen; for (const Past& e : h.events) if (e.house == i || e.rival == i) { ev.add("[" + n(int(e.id)) + "," + n(int(e.year)) + "," + q(h.tell(e)) + "]"); for (int32_t f : {e.who, e.foe}) if (f >= 0 && h.figures[static_cast<size_t>(f)].house == i && std::find(seen.begin(), seen.end(), f) == seen.end()) { seen.push_back(f); const Figure& g = h.figures[static_cast<size_t>(f)]; known.add("[" + n(int(f)) + "," + q(h.nameOf(f)) + "," + q(R->history().lived(g)) + "]"); } }
  for (int t = 0; t < R->size(); ++t) for (const Person& p : R->town(t).people()) if (p.alive && !p.player && p.house == i && ((p.inTown && !p.visitor) || p.away)) { if (count++ < 80) now.add("[" + n(p.id) + "," + q(R->town(t).fullName(p.id)) + "," + q(std::to_string(R->town(t).age(p)) + ", " + R->town(t).jobTitle(p) + ", " + siteOf(t)) + "," + n(t) + "]"); }
  return done(Obj().num("id", i).str("name", u.name).num("since", int(u.since)).num("gone", int(u.gone)).num("ruled", u.ruled ? 1 : 0).num("founder", int(u.founder)).str("founderName", u.founder >= 0 ? h.nameOf(u.founder) : "").num("count", count).raw("foes", foes.end()).raw("ev", ev.end()).raw("known", known.end()).raw("now", now.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_figure(int i) {
  const History& h = R->history(); if (i < 0 || i >= static_cast<int>(h.figures.size())) return done("null"); const Figure& f = h.figures[static_cast<size_t>(i)]; Arr up, kids, kin, ev;
  auto fig = [&](int32_t k, const char* as) { const Figure& g = h.figures[static_cast<size_t>(k)]; return "[" + n(int(k)) + "," + q(h.nameOf(k)) + "," + q(std::string(as) + ", " + R->history().lived(g)) + "]"; };
  if (f.father >= 0) up.add(fig(f.father, "Father")); if (f.mother >= 0) up.add(fig(f.mother, "Mother")); if (f.spouse >= 0) up.add(fig(f.spouse, h.figures[static_cast<size_t>(f.spouse)].female ? "Wife" : "Husband"));
  for (const Figure& g : h.figures) if (g.mother == i || g.father == i) kids.add(fig(g.id, g.female ? "Daughter" : "Son"));
  for (const Past& e : h.events) if (e.who == i || e.foe == i) ev.add("[" + n(int(e.id)) + "," + n(int(e.year)) + "," + q(h.tell(e)) + "]");
  // Everyone alive today who comes from them, by any line.
  std::vector<uint8_t> of(h.figures.size(), 0); of[static_cast<size_t>(i)] = 1; for (int pass = 0; pass < 12; ++pass) { bool more = false; for (const Figure& g : h.figures) if (!of[static_cast<size_t>(g.id)] && ((g.mother >= 0 && of[static_cast<size_t>(g.mother)]) || (g.father >= 0 && of[static_cast<size_t>(g.father)]))) { of[static_cast<size_t>(g.id)] = 1; more = true; } if (!more) break; }
  int total = 0; for (int t = 0; t < R->size(); ++t) { const auto& pp = R->town(t).people(); std::vector<uint8_t> in(pp.size(), 0); for (int pass = 0; pass < 6; ++pass) { bool more = false; for (const Person& p : pp) { const size_t k = static_cast<size_t>(p.id); if (in[k]) continue; if ((p.forebear >= 0 && of[static_cast<size_t>(p.forebear)]) || (p.mother >= 0 && in[static_cast<size_t>(p.mother)]) || (p.father >= 0 && in[static_cast<size_t>(p.father)])) { in[k] = 1; more = true; } } if (!more) break; }
    for (const Person& p : pp) if (in[static_cast<size_t>(p.id)] && p.alive && !p.player && ((p.inTown && !p.visitor) || p.away) && total++ < 60) kin.add("[" + n(p.id) + "," + q(R->town(t).fullName(p.id)) + "," + q(std::to_string(R->town(t).age(p)) + ", " + R->town(t).jobTitle(p) + ", " + siteOf(t)) + "," + n(t) + "]"); }
  return done(Obj().num("id", i).str("name", h.nameOf(i)).num("born", int(f.born)).num("died", int(f.died)).num("house", int(f.house)).str("family", h.houses[static_cast<size_t>(f.house)].name).str("home", h.places[static_cast<size_t>(f.home)].name).num("fem", f.female ? 1 : 0).num("rf", int(f.ruledFrom)).num("rt", int(f.ruledTo)).raw("up", up.end()).raw("kids", kids.end()).raw("ev", ev.end()).num("total", total).raw("kin", kin.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_travel(int i) { DeedResult r = R->travel(i); if (r.ok) hz_view(R->playerTown()); return done(result(r)); }
// ---------- the wilds
static std::string nameBand(const Band& b) { return b.legend >= 0 ? R->wilds().legends[static_cast<size_t>(b.legend)] : beastGroup(b.kind, b.count); }
// id, x, y, kind, how many, doing, named; hunting parties follow as kind 100
EMSCRIPTEN_KEEPALIVE float* hz_fauna(double t) {
  pos.clear(); pos.push_back(0); const Wilds& w = R->wilds();
  for (const Band& b : w.bands) { const Vec2 v = R->where(b, t); for (float f : {static_cast<float>(b.id), v.x, v.y, static_cast<float>(b.kind), static_cast<float>(b.count), static_cast<float>(b.act), b.legend >= 0 ? 1.0f : 0.0f}) pos.push_back(f); }
  for (const Hunt& h : w.hunts) { const Vec2 v = R->where(h, t); for (float f : {static_cast<float>(h.id), v.x, v.y, 100.0f, static_cast<float>(h.party.size()), h.back ? 1.0f : 0.0f, h.paid ? 1.0f : 0.0f}) pos.push_back(f); }
  for (const Venture& h : R->depths().ventures) { const Vec2 v = R->where(h, t); for (float f : {static_cast<float>(h.id), v.x, v.y, 101.0f, static_cast<float>(h.party.size()), h.back ? 1.0f : 0.0f, 0.0f}) pos.push_back(f); }
  pos[0] = static_cast<float>((pos.size() - 1) / 7); return pos.data();
}
EMSCRIPTEN_KEEPALIVE const char* hz_beast(int id) {
  const Wilds& w = R->wilds(); const Band* b = w.find(id); if (!b) return done("null");
  static const char* const act[] = {"Grazing", "On the move", "Running", "Hunting", "Resting", "In their den", "Prowling"}; std::string price, by; for (const Bounty& q_ : w.bounties) if (q_.band == id) { price = std::to_string(static_cast<int>(q_.coin)); by = siteOf(q_.town); }
  int out = 0; for (const Hunt& h : w.hunts) out += h.band == id;
  return done(Obj().num("id", id).str("name", nameBand(*b)).str("group", beastGroup(b->kind, b->count)).num("kind", int(b->kind)).num("count", int(b->count)).str("act", b->act == Roam::Den && b->count == 1 ? "In its den" : act[static_cast<int>(b->act)]).str("at", R->beastPlace(id, R->playerTown())).num("fed", b->fed).num("kills", int(b->kills)).num("harm", b->harm).str("foe", b->foe >= 0 && b->harm > 0.5f ? siteOf(b->foe) : "").num("bad", dangerous(b->kind) ? 1 : 0).num("monster", monstrous(b->kind) ? 1 : 0).num("named", b->legend >= 0 ? 1 : 0).str("price", price).str("by", by).num("out", out).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_odds(int id, int way, int help) { const Way k = static_cast<Way>(clampi(way, 0, 2)); const Band* b = R->wilds().find(id); return done(Obj().num("p", R->odds(id, k, help) * 100).num("mins", R->huntMinutes(id, k)).num("fee", b && monstrous(b->kind) ? 40 : 15).end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_hunt(int id, int way, int help) { DeedResult r = R->hunt(id, static_cast<Way>(clampi(way, 0, 2)), help); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_facing() { return done(q(R->facingText())); }
EMSCRIPTEN_KEEPALIVE const char* hz_face(int s) { DeedResult r = R->face(static_cast<Stance>(clampi(s, 0, 3))); if (r.ok) hz_view(R->playerTown()); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_party(int id) {
  for (const Hunt& h : R->wilds().hunts) if (h.id == id) { Arr who; const Town& t = R->town(h.town); for (Id p : h.party) who.add("[" + n(p) + "," + q(t.fullName(p)) + "," + q(std::to_string(t.age(t.people()[static_cast<size_t>(p)])) + ", " + t.jobTitle(t.people()[static_cast<size_t>(p)])) + "]"); const Band* b = R->wilds().find(h.band);
    return done(Obj().num("id", id).num("town", int(h.town)).num("back", h.back ? 1 : 0).num("paid", h.paid ? 1 : 0).num("won", h.slain >= 0 ? 1 : 0).str("after", b ? nameBand(*b) : "").num("left", static_cast<int>(std::max<Minute>(0, (h.back ? h.homeT : h.thereT) - R->now()))).raw("who", who.end()).end()); }
  return done("null");
}
EMSCRIPTEN_KEEPALIVE const char* hz_wilds() {
  const Wilds& w = R->wilds(); int c[kBeasts] = {}; Arr kinds, price, named, dread, parties; for (const Band& b : w.bands) c[static_cast<int>(b.kind)] += b.count;
  for (int k = 0; k < kBeasts; ++k) kinds.add("[" + n(k) + "," + q(beastName(static_cast<Beast>(k), c[k] != 1)) + "," + n(c[k]) + "]");
  for (const Bounty& b : w.bounties) if (const Band* x = w.find(b.band)) price.add("[" + n(int(b.band)) + "," + q(nameBand(*x)) + "," + n(int(b.coin)) + "," + n(int(b.town)) + "," + n(int(x->kind)) + "]");
  for (const Band& b : w.bands) if (b.legend >= 0 || monstrous(b.kind)) named.add("[" + n(int(b.id)) + "," + q(nameBand(b)) + "," + q(R->beastPlace(b.id, R->playerTown())) + "," + n(int(b.kills)) + "," + n(int(b.kind)) + "]");
  for (float d : w.dread) dread.add(n(d)); for (const Hunt& h : w.hunts) parties.add("[" + n(int(h.id)) + "," + n(int(h.town)) + "," + n(static_cast<int>(h.party.size())) + "," + n(h.paid ? 1 : 0) + "]");
  return done(Obj().raw("kinds", kinds.end()).raw("price", price.end()).raw("named", named.end()).raw("dread", dread.end()).raw("parties", parties.end()).num("craft", w.craft).num("killed", int(w.killed)).num("taken", int(w.taken)).num("eaten", int(w.eaten)).end());
}
// ---------- what stands on the skyline
EMSCRIPTEN_KEEPALIVE const char* hz_sight(int i) {
  if (i < 0 || i >= static_cast<int>(R->landmarks().size())) return done("null"); const Landmark& m = R->landmarks()[static_cast<size_t>(i)]; Arr with; int asked = 0;
  if (R->playerTown() >= 0) { const Town& t = home(); for (const Person& p : t.people()) { if (!p.alive || !p.inTown || p.visitor || p.player || t.age(p) < 12 || asked > 7) continue; const Rel* r = t.findRel(p.id, t.player()); if (r && r->affection >= 14) { with.add("[" + n(p.id) + "," + q(t.fullName(p.id)) + "]"); ++asked; } } }
  return done(Obj().num("id", i).str("name", m.name).str("what", landmarkKindName(m.kind)).num("kind", int(m.kind)).num("ruined", m.ruined ? 1 : 0).num("look", int(m.look)).num("town", int(m.town)).num("event", int(m.event)).num("seen", int(m.seen)).str("text", R->landmarkText(i)).str("past", R->landmarkPast(i)).num("mins", R->landmarkMinutes(i)).raw("with", with.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_visit(int i, int with) { return done(result(R->visitLandmark(i, with))); }
EMSCRIPTEN_KEEPALIVE const char* hz_worth(int site) {  // what can be seen from a settlement: its own first, then the nearest
  if (site < 0 || site >= R->size()) return done("[]"); const Site& s = R->sites()[static_cast<size_t>(site)]; Arr a; int k = 0; std::vector<int32_t> l = R->inSight({static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f});
  std::stable_partition(l.begin(), l.end(), [&](int32_t i) { return R->landmarks()[static_cast<size_t>(i)].town == site; });
  for (int32_t i : l) if (k++ < 6) { const Landmark& m = R->landmarks()[static_cast<size_t>(i)]; const float dx = static_cast<float>(m.x - s.x), dy = static_cast<float>(m.y - s.y); a.add("[" + n(int(i)) + "," + q(m.name) + "," + q(landmarkKindName(m.kind)) + "," + n(std::sqrt(dx * dx + dy * dy) * kCellKm) + "," + n(int(m.seen)) + "," + n(m.town == site ? 1 : 0) + "]"); }
  return done(a.end());
}
// ---------- the old places
static std::string relicRow(int id, const Relic& r) { return "[" + n(id) + "," + q(R->relicName(id)) + "," + n(int(r.kind)) + "," + n(r.read ? 1 : 0) + "," + n(r.worth) + "," + n(int(r.house)) + "," + q(r.house >= 0 ? R->history().houses[static_cast<size_t>(r.house)].name : "") + "," + q(R->relicText(id)) + "]"; }
EMSCRIPTEN_KEEPALIVE const char* hz_delve(int i) {
  const Depths& w = R->depths(); if (i < 0 || i >= static_cast<int>(w.delves.size())) return done("null"); const Mark& m = R->history().marks[static_cast<size_t>(i)]; const Delve& d = w.delves[static_cast<size_t>(i)]; int been = 0; for (const Hall& a : d.halls) been += a.been;
  Arr lost, out_; const int day = static_cast<int>(R->now() / kDay); for (const Missing& x : w.missing) if (x.delve == i && x.found && x.until > 0) lost.add("[" + n(int(x.town)) + "," + n(x.who) + "," + q(R->town(x.town).fullName(x.who)) + "," + n(day - x.since) + "]"); for (const Venture& v : w.ventures) if (v.delve == i && !v.back) out_.add("[" + n(int(v.town)) + "," + n(int(v.party.size())) + "]");
  return done(Obj().num("id", i).str("name", m.name).num("kind", int(m.kind)).num("event", int(m.event)).str("text", R->delveText(i)).num("mins", R->delveMinutes(i)).num("been", been).num("halls", been == 0 ? 0 : static_cast<int>(d.halls.size())).num("left", been == 0 ? -1 : 1).raw("lost", lost.end()).raw("out", out_.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_deep() {
  const Depths& w = R->depths(); if (w.inside < 0) return done("null"); const Delve& d = w.delves[static_cast<size_t>(w.inside)]; Arr halls, gaps, things, party, names, odds, lost, haunts; const std::string said = R->hallText(); const int day = static_cast<int>(R->now() / kDay);
  for (size_t i = 0; i < d.halls.size(); ++i) { const Hall& a = d.halls[i]; if (a.seen) halls.add("[" + n(static_cast<int>(i)) + "," + q(a.been ? hallName(a.kind) : "") + "," + n(int(a.level)) + "," + n(a.x) + "," + n(a.y) + "," + n(a.w) + "," + n(a.h) + "," + n(a.been ? 1 : 0) + "," + n(a.been ? int(a.kind) : -1) + "," + n(int(a.gx)) + "," + n(int(a.gy)) + "," + n(int(a.look)) + "]"); }
  for (size_t i = 0; i < d.gaps.size(); ++i) { const Gap& g = d.gaps[i]; const Hall &a = d.halls[static_cast<size_t>(g.a)], &b = d.halls[static_cast<size_t>(g.b)]; if ((!a.been && !b.been) || (g.kind == GapKind::Hidden && g.shut)) continue; bool key = false; for (const Relic& r : d.relics) key = key || (r.kind == RelicKind::Key && r.look == i && r.held == Held::Carried); gaps.add("[" + n(static_cast<int>(i)) + "," + n(int(g.a)) + "," + n(int(g.b)) + "," + n(int(g.kind)) + "," + n(g.shut ? 1 : 0) + "," + n(key ? 1 : 0) + "," + n(int(a.gx)) + "," + n(int(a.gy)) + "," + n(int(b.gx)) + "," + n(int(b.gy)) + "," + n(int(a.level)) + "," + n(int(b.level)) + "]"); }
  for (size_t i = 0; i < d.relics.size(); ++i) { const Relic& r = d.relics[i]; if (r.hall == w.at && !r.hidden && r.held == Held::There) things.add(relicRow(relicId(w.inside, static_cast<int>(i)), r)); }
  for (const Haunt& h : d.haunts) if (h.seen && !h.gone) haunts.add("[" + n(int(h.hall)) + "," + n(int(h.kind)) + "," + n(int(h.count)) + "]");
  const Town& t = R->town(R->playerTown()); for (Id p : w.party) party.add(q(t.fullName(p))); for (const Missing& m : w.missing) if (m.delve == w.inside && m.until == -1) party.add(q(R->town(m.town).fullName(m.who)));
  for (int32_t f : R->namesKnown()) names.add("[" + n(int(f)) + "," + q(R->history().nameOf(f)) + "]"); const std::string facing = R->deepFacing(); if (!facing.empty()) for (int s = 0; s < 4; ++s) odds.add(n(R->deepOdds(static_cast<Stance>(s)) * 100));
  for (const Missing& m : w.missing) if (m.delve == w.inside && m.hall == w.at && m.until > 0) lost.add("[" + q(R->town(m.town).fullName(m.who)) + "," + n(m.dead ? 1 : 0) + "," + n(day - m.since) + "]");
  return done(Obj().num("id", int(w.inside)).str("name", R->history().marks[static_cast<size_t>(w.inside)].name).num("kind", int(R->history().marks[static_cast<size_t>(w.inside)].kind)).num("at", int(w.at)).str("text", said).num("light", int(w.light)).num("dark", said.rfind("It is completely dark", 0) == 0 ? 1 : 0).str("facing", facing).num("beast", w.band >= 0 || (w.haunt >= 0 && d.haunts[static_cast<size_t>(w.haunt)].kind < HauntKind::Dead) ? 1 : 0).num("hurt", t.people()[static_cast<size_t>(t.player())].injury).num("nerve", w.nerve).num("home", R->delveMinutes(w.inside)).str("town", t.name()).raw("odds", odds.end()).raw("halls", halls.end()).raw("gaps", gaps.end()).raw("things", things.end()).raw("party", party.end()).raw("names", names.end()).raw("lost", lost.end()).raw("haunts", haunts.end()).end());
}
EMSCRIPTEN_KEEPALIVE const char* hz_pack() { Arr a; const Depths& w = R->depths(); for (size_t i = 0; i < w.delves.size(); ++i) for (size_t k = 0; k < w.delves[i].relics.size(); ++k) if (w.delves[i].relics[k].held == Held::Carried && (w.delves[i].relics[k].kind != RelicKind::Key || w.inside == static_cast<int>(i))) a.add(relicRow(relicId(static_cast<int>(i), static_cast<int>(k)), w.delves[i].relics[k])); return done(a.end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_kin(int house) { Arr a; const Town& t = home(); int k = 0; if (house >= 0) for (const Person& p : t.people()) if (p.alive && p.inTown && !p.visitor && !p.player && p.house == house && t.age(p) > 12 && k++ < 5) a.add("[" + n(p.id) + "," + q(t.fullName(p.id)) + "," + n(t.age(p)) + "," + q(t.jobTitle(p)) + "]"); return done(a.end()); }
EMSCRIPTEN_KEEPALIVE const char* hz_magic() {
  const Magic& w = R->magic(); Arr known, hermits, haunts, gifted, out; const int mt = R->playerTown();
  for (int g = 0; g < kSchools; ++g) known.add("[" + n(w.known[g]) + "," + q(schoolName(static_cast<School>(g))) + "," + q(schoolText(static_cast<School>(g))) + "]");
  for (size_t i = 0; i < w.exiles.size(); ++i) { const Exile& x = w.exiles[i]; if (x.mark < 0) continue; const Town& t = R->town(x.town); Id who = None; for (const Person& p : t.people()) if (p.soul == x.soul) { who = p.id; break; } if (who < 0) continue; const Mage* g = w.find(x.soul);
    hermits.add("[" + n(static_cast<int>(i)) + "," + n(int(x.mark)) + "," + n(int(x.town)) + "," + n(who) + "," + q(t.fullName(who)) + "," + q(R->history().marks[static_cast<size_t>(x.mark)].name) + "," + n(R->hermitMinutes(static_cast<int>(i))) + "," + q(g && g->renown == Renown::Known ? schoolName(g->school) : "") + "]"); }
  for (const Haunting& h : w.haunts) if (h.known && h.town == view) haunts.add("[" + n(int(h.id)) + "," + n(h.who) + "," + q(T->fullName(h.who)) + "," + n(h.place) + "]");
  for (const Mage& g : w.mages) if (g.renown != Renown::Hidden) for (const Person& p : T->people()) if (p.soul == g.soul && p.alive && p.inTown && !p.visitor) gifted.add("[" + n(p.id) + "," + q(T->fullName(p.id)) + "," + q(g.renown == Renown::Known ? "Known for " + std::string(schoolName(g.school)) : "People whisper about them") + "]");
  Arr charged; for (const Charge& c : w.charges) if (c.town == view && c.soul != kPlayerSoul) for (const Person& p : T->people()) if (p.soul == c.soul) charged.add("[" + n(p.id) + "," + q(T->fullName(p.id)) + "," + q("Accused of witchcraft, to be heard in " + n(std::max(0, c.due - T->today())) + " days") + "]");
  for (int t = 0; t < R->size(); ++t) if (R->town(t).outcast()) out.add(n(t));
  Arr spells, things; for (const Spell& s : w.spells) { const bool onSomeone = s.a == School::Mend || s.a == School::Sight || s.a == School::Curse || s.b == School::Mend || s.b == School::Sight || s.b == School::Curse; spells.add("[" + q(s.name) + "," + q(schoolName(s.a)) + "," + q(schoolName(s.b)) + "," + n(s.skill) + "," + n(onSomeone ? 1 : 0) + "," + n(s.a == School::Curse || s.b == School::Curse ? 1 : 0) + "]"); }
  for (const Thing& t : R->craft().things) if (finished(t.form) && t.form != Form::Candle && t.charm < 0) things.add("[" + n(t.id) + "," + q(thingName(t, static_cast<int32_t>(R->now() / kDay))) + "]");
  const Id warden = T->manaWarden();
  return done(Obj().num("mana", w.mana).str("manaName", manaName(w.mana)).str("warden", warden >= 0 ? T->fullName(warden) : "").num("read", w.lesson >= home().today() ? 1 : 0).num("glow", w.shining > static_cast<int>(R->now() / 60) ? 1 : 0).num("warded", R->depths().inside < 0 && home().player() >= 0 ? home().warded(home().people()[static_cast<size_t>(home().player())].act.place) : 0.0f).raw("spells", spells.end()).raw("things", things.end()).raw("known", known.end()).num("strain", w.strain).str("charge", R->chargeText()).raw("out", out.end()).num("shut", home().outcast() ? 1 : 0).num("blessed", w.blessed > static_cast<int>(R->now() / kDay) ? 1 : 0).raw("hermits", hermits.end()).raw("haunts", haunts.end()).raw("gifted", gifted.end()).raw("charged", charged.end()).str("temper", temperName(w.temper[static_cast<size_t>(view)])).num("mt", mt).end());
}
EMSCRIPTEN_KEEPALIVE int hz_teaches(int id) { if (!okP(id) || view != R->playerTown()) return 0; const Mage* g = R->magic().find(T->people()[static_cast<size_t>(id)].soul); const Rel* k = T->findRel(id, T->player()); return g && (g->renown == Renown::Known || (k && k->affection * 0.6f + k->trust * 0.6f > 38)); }
EMSCRIPTEN_KEEPALIVE const char* hz_cast(int g, int target) { DeedResult r = R->cast(static_cast<School>(clampi(g, 0, kSchools - 1)), target); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_study(int g) { DeedResult r = R->study(static_cast<School>(clampi(g, 0, kSchools - 1))); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_enchant(int thing, int g) { DeedResult r = R->enchant(thing, static_cast<School>(clampi(g, 0, kSchools - 1))); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_invent(int a, int b, const char* name) { DeedResult r = R->invent(static_cast<School>(clampi(a, 0, kSchools - 1)), static_cast<School>(clampi(b, 0, kSchools - 1)), name); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_spell(int i, int target) { DeedResult r = R->castSpell(i, target); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_learn(int id) { DeedResult r = R->learnFrom(id); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_hermit(int i, int learn) { return done(result(R->visitHermit(i, learn != 0))); }
EMSCRIPTEN_KEEPALIVE const char* hz_bless() { DeedResult r = R->askBlessing(); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_plea(int p) { DeedResult r = R->answerCharge(static_cast<Plea>(clampi(p, 0, 2))); R->sync(); return done(result(r)); }
EMSCRIPTEN_KEEPALIVE const char* hz_enter(int i, int help, int torches) { return done(result(R->enter(i, help, torches))); }
EMSCRIPTEN_KEEPALIVE const char* hz_step(int to, int careful) { return done(result(R->step(to, careful != 0))); }
EMSCRIPTEN_KEEPALIVE const char* hz_search() { return done(result(R->search())); }
EMSCRIPTEN_KEEPALIVE const char* hz_force(int g) { return done(result(R->force(g))); }
EMSCRIPTEN_KEEPALIVE const char* hz_take(int id) { return done(result(R->take(id))); }
EMSCRIPTEN_KEEPALIVE const char* hz_read(int id) { return done(result(R->readRelic(id))); }
EMSCRIPTEN_KEEPALIVE const char* hz_stand(int s) { return done(result(R->stand(static_cast<Stance>(clampi(s, 0, 3))))); }
EMSCRIPTEN_KEEPALIVE const char* hz_speak(int f) { return done(result(R->speakName(f))); }
EMSCRIPTEN_KEEPALIVE const char* hz_free() { return done(result(R->freeTrapped())); }
EMSCRIPTEN_KEEPALIVE const char* hz_goout() { return done(result(R->leaveDeep())); }
EMSCRIPTEN_KEEPALIVE const char* hz_sell(int id) { return done(result(R->sellRelic(id))); }
EMSCRIPTEN_KEEPALIVE const char* hz_give(int id, int p) { return done(okP(p) || (p >= 0 && p < static_cast<int>(home().people().size())) ? result(R->giveRelic(id, p)) : result({false, ""})); }
EMSCRIPTEN_KEEPALIVE const char* hz_venture(int id) {
  for (const Venture& h : R->depths().ventures) if (h.id == id) { Arr who; const Town& t = R->town(h.town); for (Id p : h.party) who.add("[" + n(p) + "," + q(t.fullName(p)) + "," + q(std::to_string(t.age(t.people()[static_cast<size_t>(p)])) + ", " + t.jobTitle(t.people()[static_cast<size_t>(p)])) + "]");
    return done(Obj().num("id", id).num("town", int(h.town)).num("mark", int(h.delve)).num("back", h.back ? 1 : 0).num("won", h.result == 1 ? 1 : 0).num("bad", h.result == 3 ? 1 : 0).raw("who", who.end()).end()); }
  return done("null");
}
EMSCRIPTEN_KEEPALIVE void hz_close_road(int road, int days) { R->closeRoad(road, days); }
EMSCRIPTEN_KEEPALIVE const char* hz_locate(int id) { if (!okP(id)) return done("null"); Spot s = locate(T->people()[static_cast<size_t>(id)].soul); return done("[" + n(s.town) + "," + n(s.id) + "," + n(s.away ? 1 : 0) + "]"); }
EMSCRIPTEN_KEEPALIVE const char* hz_hash() { return done(q(std::to_string(R->hash()))); }
}
