#include "HorizonDoings.h"

#include "HorizonTrail.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace hz
{
namespace
{
std::string coins(float much)
{
	const int n = static_cast<int>(std::lround(much));
	return std::to_string(n) + (n == 1 ? " coin" : " coins");
}

void keep(std::vector<Sheet>& all, Sheet sheet)
{
	if (sheet.list.empty()) { return; }
	if (sheet.list.size() > 9) { sheet.list.resize(9); }
	all.push_back(std::move(sheet));
}

DeedResult said(std::string text) { return {true, std::move(text)}; }

const Person& person(const Town& town, Id id) { return town.people()[static_cast<size_t>(id)]; }

std::string kindOf(const Place& p)
{
	std::string s = placeKindName(p.kind);
	for (char& c : s) { if (c >= 'A' && c <= 'Z') { c = static_cast<char>(c + 32); } }
	return s;
}

const char* floorName(bool up) { return up ? "upstairs" : "downstairs"; }

Chamber after(Chamber c) { return static_cast<Chamber>((static_cast<int>(c) + 1) % kChambers); }

std::string listRooms(const std::vector<Chamber>& all)
{
	std::string s;
	for (size_t i = 0; i < all.size(); ++i) { s += (i == 0 ? "a " : i + 1 == all.size() ? " and a " : ", a ") + std::string(chamberName(all[i])); }
	return s;
}

/** An empty plot, from buying it until the house on it is finished. */
void plotSheets(Region& region, Id plot, std::vector<Sheet>& all)
{
	Region* r = &region;
	const int here = region.playerTown(), house = region.houseAt(here, plot);
	if (house < 0)
	{
		const std::string no = region.whyNoPlot(plot);
		Sheet sale{"An empty plot", "It is pegged out with string, and waits for somebody to build on it. " + (no.empty() ? std::string("It could be yours.") : no), {}};
		if (no.empty()) { sale.list.push_back({"Buy it, for " + coins(region.plotPrice(plot)), [r, plot] { return r->buyPlot(plot); }}); }
		else { sale.list.push_back({"Look it over", [r, plot] { return said("There is room for " + std::to_string(r->roomsAcross(plot)) + " side by side behind the main room, and an upstairs if anybody wanted one."); }}); }
		keep(all, std::move(sale));
		return;
	}
	const Dwelling& h = region.homestead().houses[static_cast<size_t>(house)];
	if (h.done) { return; }
	const Plan plan = h.plan;
	const std::string made = std::string("Walls of ") + stuffName(plan.walls) + " and a roof of " + stuffName(plan.roof) + ". Behind the main room, " + (plan.ground.empty() ? "nothing" : listRooms(plan.ground)) + ". " + (plan.upper.empty() ? "No upstairs" : "Upstairs, " + listRooms(plan.upper)) + (plan.cellar ? ", and a cellar." : ".");

	Sheet work{"Your plot", "", {}};
	const Need stage = region.houseStage(house);
	const int left = static_cast<int>(std::ceil(region.houseHours(house) - h.work));
	work.note = (h.work <= 0 ? "Nothing stands on it yet." : stage == Need::Walls ? "The walls are going up." : stage == Need::Roof ? "The roof is going on." : "It wants floors and doors.") + std::string(" There are about ") + std::to_string(left) + " hours of work left in it.";
	const std::string no = region.whyNotBuild(plot);
	if (no.empty()) { work.list.push_back({"Work on it for four hours", [r, plot] { return r->buildShift(plot); }}); }
	else { work.note += " " + no; }
	const std::pair<Need, std::string> needs[] = {{Need::Walls, std::string(stuffName(plan.walls)) + " for the walls"}, {Need::Roof, std::string(stuffName(plan.roof)) + " for the roof"}, {Need::Inside, "timber for floors and doors"}};
	for (const auto& [need, what] : needs)
	{
		const Need n = need;
		const float price = region.haulPrice(house, n);
		if (price > 0) { work.list.push_back({"Have the " + what + " carted in, for " + coins(price), [r, plot, n] { return r->haulStuff(plot, n); }}); }
	}
	for (const auto& [need, what] : needs)
	{
		const Need n = need;
		if (region.houseNeeds(house, n) <= h.have[static_cast<int>(n)]) { continue; }
		work.list.push_back({"Stack what you carry of the " + what, [r, plot, n] { return r->bringStuff(plot, n); }});
		break;  // in the order they are used
	}
	const int hands = h.hands;
	if (hands < 6) { work.list.push_back({(hands ? "Hire another helper, besides the " + std::to_string(hands) + " you have," : std::string("Hire a helper")) + " at 9 coins a day", [r, plot, hands] { return r->hireHands(plot, hands + 1); }}); }
	if (hands > 0) { work.list.push_back({"Send the helpers home", [r, plot] { return r->hireHands(plot, 0); }}); }
	if (!h.diary.empty()) { work.list.push_back({"Think back over the work", [line = h.diary.back()] { return said(line); }}); }
	keep(all, std::move(work));

	if (h.work > 0) { return; }
	Sheet draw{"The plan of your house", made, {}};
	auto offer = [&](const std::string& label, const Plan& p) { if (draw.list.size() < 9 && region.whyNotPlan(plot, p).empty()) { draw.list.push_back({label, [r, plot, p] { return r->planHouse(plot, p); }}); } };
	for (const Need n : {Need::Walls, Need::Roof})
	{
		// The next thing it could be made of that somebody sells.
		const std::vector<Stuff> could = Region::buildingStuff(n);
		const Stuff now = n == Need::Walls ? plan.walls : plan.roof;
		const auto at = std::find(could.begin(), could.end(), now);
		size_t i = at == could.end() ? 0 : static_cast<size_t>(at - could.begin());
		for (size_t k = 0; k < could.size(); ++k)
		{
			i = (i + 1) % could.size();
			if (rareStuff(could[i]) || could[i] == Stuff::Bone || could[i] == Stuff::Feather) { continue; }
			Plan p = plan;
			(n == Need::Walls ? p.walls : p.roof) = could[i];
			offer(std::string(n == Need::Walls ? "Make the walls of " : "Make the roof of ") + stuffName(could[i]), p);
			break;
		}
	}
	if (static_cast<int>(plan.ground.size()) < region.roomsAcross(plot)) { Plan p = plan; p.ground.push_back(Chamber::Storeroom); offer("Add a room downstairs", p); }
	if (plan.upper.empty()) { Plan p = plan; p.upper = {Chamber::Bedroom}; offer("Add an upstairs", p); }
	else
	{
		if (static_cast<int>(plan.upper.size()) < region.roomsAcross(plot)) { Plan p = plan; p.upper.push_back(Chamber::GuestRoom); offer("Add a room upstairs", p); }
		Plan p = plan;
		p.upper.pop_back();
		offer(p.upper.empty() ? "Leave out the upstairs" : "Take away a room upstairs", p);
	}
	{ Plan p = plan; p.cellar = !p.cellar; offer(p.cellar ? "Dig a cellar" : "Leave out the cellar", p); }
	if (plan.ground.size() > 1) { Plan p = plan; p.ground.pop_back(); offer("Take away a room downstairs", p); }
	for (const bool up : {false, true})
	{
		const std::vector<Chamber>& rooms = up ? plan.upper : plan.ground;
		for (size_t i = rooms.size(); i-- > 0;)
		{
			Plan p = plan;
			Chamber& c = (up ? p.upper : p.ground)[i];
			do { c = after(c); } while (up && c == Chamber::Forge);
			offer(std::string("Make the ") + chamberName(rooms[i]) + " " + floorName(up) + " a " + chamberName(c), p);
		}
	}
	keep(all, std::move(draw));
}

/** What a finished house of the player's own can still be turned into. */
void roomSheet(Region& region, Id place, std::vector<Sheet>& all)
{
	Region* r = &region;
	const int house = region.houseAt(region.playerTown(), place);
	if (house < 0) { return; }
	const Dwelling& h = region.homestead().houses[static_cast<size_t>(house)];
	if (!h.done) { return; }
	Sheet rooms{"The rooms you built", "Each change takes an afternoon and 25 coins.", {}};
	for (const bool up : {false, true})
	{
		const std::vector<Chamber>& list = up ? h.plan.upper : h.plan.ground;
		for (size_t i = 0; i < list.size(); ++i)
		{
			Chamber to = after(list[i]);
			if (up && to == Chamber::Forge) { to = after(to); }
			const int n = static_cast<int>(i);
			rooms.list.push_back({std::string("Make the ") + chamberName(list[i]) + " " + floorName(up) + " a " + chamberName(to), [r, place, up, n, to] { return r->changeRoom(place, up, n, to); }});
		}
	}
	keep(all, std::move(rooms));
}

/** Names nobody uses yet, the same ones each time for the same spot. */
std::vector<std::string> newNames(const Region& region, Vec2 cell, size_t many)
{
	static const char* const first[] = {"Thorn", "Ash", "Amber", "Copper", "Stone", "Fern", "Mist", "Oaken", "Hollow", "Bright", "Wren", "Cinder", "Long", "Hazel", "Frost", "Harrow"};
	static const char* const last[] = {"wick", "holt", "brook", "stead", "ford", "moor", "field", "watch", "hearth", "dale", "well", "reach"};
	std::vector<std::string> names;
	uint32_t s = static_cast<uint32_t>(cell.x) * 7919u + static_cast<uint32_t>(cell.y) * 104729u + 17u;
	for (int tries = 0; tries < 200 && names.size() < many; ++tries)
	{
		s = s * 1664525u + 1013904223u;
		const std::string name = std::string(first[(s >> 24) % 16]) + last[(s >> 16) % 12];
		bool taken = std::find(names.begin(), names.end(), name) != names.end();
		for (const Site& site : region.sites()) { taken |= site.name == name; }
		for (const OldPlace& old : region.history().places) { taken |= old.name == name; }
		if (!taken) { names.push_back(name); }
	}
	return names;
}

/** Out in the country, where nobody lives yet. */
void foundSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Vec2 cell = region.playerCell();
	if (!region.playerOutside() || !region.whyNotFound(cell).empty()) { return; }
	static const char* const by[] = {"trade", "farming", "fishing", "mining", "felling timber", "herding"};
	Sheet start{"Start a settlement here", region.groundText(cell) + " It takes 100 coins for tools, rope, seed and canvas.", {}};
	const std::vector<Living> livings = region.livingsAt(cell);
	const std::vector<std::string> names = newNames(region, cell, 3);
	for (size_t l = 0; l < livings.size() && l < 3; ++l)
	{
		for (const std::string& name : names)
		{
			const Living living = livings[l];
			if (static_cast<size_t>(living) >= std::size(by)) { continue; }
			start.list.push_back({"Call it " + name + ", and live by " + by[static_cast<size_t>(living)], [r, name, living] { return r->found(r->playerCell(), name, living); }});
		}
	}
	keep(all, std::move(start));
}

/** In a settlement the player started. */
void colonySheets(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const int here = region.playerTown(), colony = region.colonyOf(here);
	if (region.playerOutside()) { return; }
	const Town& town = region.town(here);
	if (colony < 0)
	{
		// Somewhere else, where people could hear about it.
		Sheet far{"Your settlements", "", {}};
		for (const Colony& c : region.realm().list)
		{
			const int n = region.colonyOf(c.town);
			const std::string& name = region.sites()[static_cast<size_t>(c.town)].name;
			if (far.list.size() > 7) { break; }
			if (!c.diary.empty()) { far.list.push_back({"What is the news from " + name + "?", [line = c.diary.back()] { return said(line); }}); }
			far.list.push_back({"Tell everybody here about " + name + ", for 30 coins", [r, n] { return r->callSettlers(n); }});
		}
		keep(all, std::move(far));
		return;
	}
	const Colony& c = region.realm().list[static_cast<size_t>(colony)];
	int people = 0;
	for (const Person& p : town.people()) { people += p.alive && p.inTown && !p.visitor; }
	const int canvas = region.underCanvas(here) - region.journeysTo(here), coming = region.journeysTo(here);
	Sheet own{town.name(), "", {}};
	own.note = std::string("A ") + colonyStage(c.stage) + " of " + std::to_string(people) + (people == 1 ? " person" : " people") + ".";
	if (canvas > 0) { own.note += " " + std::to_string(canvas) + (canvas == 1 ? " household sleeps" : " households sleep") + " under canvas."; }
	if (coming > 0) { own.note += " " + std::to_string(coming) + (coming == 1 ? " more is" : " more are") + " on the road here."; }
	own.note += " There are " + coins(town.treasury()) + " in the common chest.";
	if (c.hungry > 0) { own.note += " There is not enough to eat."; }
	if (people > 1) { const float think = region.regardIn(c); own.note += think > 40 ? " They think the world of you." : think > 10 ? " They are glad of you." : think > -10 ? " They have not made up their minds about you." : " They are losing patience with you."; }
	if (c.project >= 0)
	{
		const std::string what = kindOf(town.places()[static_cast<size_t>(c.project)]);
		own.note += " The next thing to go up is a " + what + ", with about " + std::to_string(std::max(1, static_cast<int>(std::ceil(c.hours - c.done)))) + " hours of work left in it.";
		own.list.push_back({"Work on the " + what + " for four hours", [r] { return r->lendHand(); }});
	}
	own.list.push_back({"Put 50 coins in the common chest", [r] { return r->chest(50); }});
	if (c.led)
	{
		own.list.push_back({"Take 50 coins out of it", [r] { return r->chest(-50); }, true});
		static const char* const tax[] = {"no tax", "a light tax", "a heavy tax"};
		const int now = c.tax, next = (now + 1) % 3;
		const bool open = c.open, pot = c.pot;
		own.list.push_back({std::string("Ask for ") + tax[next] + " instead of " + tax[now], [r, colony, next, open, pot] { return r->setLaw(colony, next, open, pot); }});
		own.list.push_back({open ? "Let only those come who are asked" : "Let anybody come who wants to", [r, colony, now, open, pot] { return r->setLaw(colony, now, !open, pot); }});
		own.list.push_back({pot ? "Stop feeding the hungry from the chest" : "Feed the hungry from the chest", [r, colony, now, open, pot] { return r->setLaw(colony, now, open, !pot); }});
	}
	if (!c.diary.empty())
	{
		own.list.push_back({"Think back over how it has gone", [lines = c.diary] {
			std::string text;
			for (size_t i = lines.size() > 3 ? lines.size() - 3 : 0; i < lines.size(); ++i) { text += (text.empty() ? "" : " ") + lines[i]; }
			return said(text); }});
	}
	keep(all, std::move(own));
	if (!c.led) { return; }
	Sheet next{"What to build next", "They will build what you ask for. Anything the chest can't pay for takes longer.", {}};
	for (const Id id : region.couldRaise(colony))
	{
		if (id == c.project || next.list.size() > 8) { continue; }
		next.list.push_back({"A " + kindOf(town.places()[static_cast<size_t>(id)]) + ", for " + coins(region.raiseCost(c, id)), [r, id] { return r->raiseNext(id); }});
	}
	keep(all, std::move(next));
}

const char* const Bag = "What you carry";
const char* const Table = "Your workbench";
const char* const Shape = "What should it be?";
const char* const Fire = "How hot a fire?";
const char* const Shelf = "Books about magic";

std::string capital(std::string s)
{
	if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') { s[0] = static_cast<char>(s[0] - 32); }
	return s;
}

/** When it fails nothing is used up, so everything stays out for another try. */
DeedResult work(Region& region, Bench& bench, Verb v, const std::vector<int32_t>& with, Form shape = Form::Raw, Heat heat = Heat::Steady)
{
	const DeedResult went = region.make(v, with, shape, heat);
	if (went.ok) { bench.things.clear(); }
	bench.next = went.ok ? Bag : Table;
	return went;
}

/** Finding, buying, carrying and making. */
void craftSheets(Region& region, Bench& bench, std::vector<Sheet>& all)
{
	Region* r = &region;
	Bench* b = &bench;
	const Craft& craft = region.craft();
	const int32_t today = static_cast<int32_t>(region.now() / kDay);
	std::vector<int32_t>& out = bench.things;
	out.erase(std::remove_if(out.begin(), out.end(), [&](int32_t id) { return id != 0 && !craft.find(id); }), out.end());
	if (out.empty()) { bench.verb = -1; }

	if (!out.empty())
	{
		Sheet table{Table, "You have taken out ", {}};
		for (size_t i = 0; i < out.size(); ++i) { table.note += (i == 0 ? "" : i + 1 == out.size() ? " and " : ", ") + (out[i] == 0 ? std::string("water") : thingName(*craft.find(out[i]), today)); }
		table.note += ".";
		if (out.size() == 1 && out[0] != 0) { table.note += " " + thingText(*craft.find(out[0]), today); }
		std::vector<Verb> ways;
		for (int v = 0; v < kVerbs; ++v) { if (region.whyNotMake(static_cast<Verb>(v), out).empty()) { ways.push_back(static_cast<Verb>(v)); } }
		constexpr int Each = 7;
		const int pages = (static_cast<int>(ways.size()) + Each - 1) / Each;
		if (pages > 0) { bench.ways %= pages; }
		const std::vector<int32_t> with = out;
		for (size_t i = static_cast<size_t>(bench.ways * Each); i < ways.size() && i < static_cast<size_t>((bench.ways + 1) * Each); ++i)
		{
			const Verb v = ways[i];
			const float fee = region.toll(v);
			table.list.push_back({capital(verbName(v)) + (fee > 0 ? ", for " + coins(fee) : ""), [r, b, v, with] {
				const bool hot = v == Verb::Boil || v == Verb::Bake || v == Verb::Smelt;
				if (!shapesFor(v).empty() || hot) { b->verb = static_cast<int>(v); b->next = hot ? Fire : Shape; return said(""); }
				return work(*r, *b, v, with); }});
		}
		if (pages > 1) { table.list.push_back({"Other ways to work", [b] { ++b->ways; b->next = Table; return said(""); }}); }
		table.list.push_back({"Clear the bench", [b] { b->things.clear(); b->next = Bag; return said(""); }});
		keep(all, std::move(table));

		if (bench.verb >= 0)
		{
			const Verb v = static_cast<Verb>(bench.verb);
			auto make = [r, b, v, with](Form f, Heat h) { return [r, b, v, with, f, h] { b->verb = -1; return work(*r, *b, v, with, f, h); }; };
			Sheet shape{Shape, "", {}}, fire{Fire, "", {{"Gentle", make(Form::Raw, Heat::Gentle)}, {"Steady", make(Form::Raw, Heat::Steady)}, {"Fierce", make(Form::Raw, Heat::Fierce)}}};
			for (const Form f : shapesFor(v)) { shape.list.push_back({capital(formName(f)), make(f, Heat::Steady)}); }
			keep(all, shape.list.empty() ? std::move(fire) : std::move(shape));
		}
		if (out.size() == 1 && out[0] != 0)
		{
			const int32_t id = out[0];
			const Thing& thing = *craft.find(id);
			Sheet one{capital(thingName(thing, today)), "", {}};
			one.list.push_back({edible(thing) ? "Eat or drink it" : wielded(thing.form) ? (craft.wield == id ? "Put it away" : "Take it in hand") : worn(thing.form) ? (craft.wear == id ? "Take it off" : "Put it on") : "Use it", [r, id] { return r->useThing(id); }});
			if (const float offer = region.offerFor(id); offer > 0) { one.list.push_back({"Sell it, for " + coins(offer), [r, id] { return r->sellThing(id); }}); }
			if (finished(thing.form) && thing.charm < 0 && region.magic().known[static_cast<int>(School::Enchant)] > 0)
			{
				for (int g = 0; g < kSchools && one.list.size() < 8; ++g)
				{
					const School bound = static_cast<School>(g);
					if (bound != School::Enchant && region.magic().known[g] > 0) { one.list.push_back({std::string("Put ") + schoolName(bound) + " into it", [r, id, bound] { return r->enchant(id, bound); }, false, static_cast<int>(School::Enchant), g}); }
				}
			}
			one.list.push_back({"Leave it behind", [r, id] { return r->dropThing(id); }, true});
			keep(all, std::move(one));
		}
	}
	if (!craft.things.empty() || !out.empty())
	{
		constexpr int Each = 7;
		const int pages = (static_cast<int>(craft.things.size()) + Each - 1) / Each;
		if (pages > 0) { bench.carried %= pages; }
		Sheet bag{Bag, "Take out whatever you want to work on together, or one thing to use or sell.", {}};
		for (size_t i = static_cast<size_t>(bench.carried * Each); i < craft.things.size() && i < static_cast<size_t>((bench.carried + 1) * Each); ++i)
		{
			const Thing& t = craft.things[i];
			const int32_t id = t.id;
			const bool taken = std::find(out.begin(), out.end(), id) != out.end();
			bag.list.push_back({(taken ? "Put back: " : "Take out: ") + thingName(t, today) + (t.count > 1 ? " (" + std::to_string(t.count) + ")" : ""), [b, id, taken] {
				if (taken) { b->things.erase(std::remove(b->things.begin(), b->things.end(), id), b->things.end()); }
				else if (b->things.size() < 8) { b->things.push_back(id); }
				b->next = Bag;
				return said(""); }});
		}
		const bool wet = std::find(out.begin(), out.end(), 0) != out.end();
		if (!wet) { bag.list.push_back({"Fetch some water", [b] { if (b->things.size() < 8) { b->things.push_back(0); } b->next = Bag; return said(""); }}); }
		if (pages > 1) { bag.list.push_back({"Show the rest", [b] { ++b->carried; b->next = Bag; return said(""); }}); }
		keep(all, std::move(bag));
	}

	if (region.shopRefusal().empty())
	{
		Sheet sale{"For sale here", "", {}};
		for (const Offer& o : region.offers()) { const Stuff s = o.stuff; sale.list.push_back({"Buy " + std::string(stuffName(s)) + ", for " + coins(o.price), [r, s] { return r->buyStuff(s, 1); }}); }
		keep(all, std::move(sale));
	}
	Sheet look{"Look for materials", "Each of these takes two and a half hours.", {}};
	static const char* const where[] = {"along the fields", "in the woods", "by the water", "in the hills"};
	for (int g = 0; g < static_cast<int>(Ground::Count); ++g)
	{
		const Ground ground = static_cast<Ground>(g);
		const std::vector<Growing> grows = region.growing(ground);
		if (grows.empty()) { continue; }
		look.list.push_back({std::string("See what there is ") + where[g], [r, ground] { return r->gather(ground); }});
		const Stuff best = grows[0].stuff;
		look.list.push_back({"Look for " + std::string(stuffName(best)) + " " + where[g], [r, ground, best] { return r->gather(ground, best); }});
	}
	keep(all, std::move(look));
}

/** A name for a spell made of two schools. The player made it, so it sounds like a thing and not like a lesson. */
std::string spellName(School a, School b)
{
	static const char* const first[kSchools] = {"Mercy", "Glass", "Rain", "Ash", "Thorn", "Ember", "Silver", "Threshold", "Green", "Mask"};
	static const char* const second[kSchools] = {"hand", "eye", "fall", "voice", "word", "light", "bell", "door", "root", "face"};
	return std::string(first[static_cast<int>(a)]) + second[static_cast<int>(b)];
}

/** An evening with a book, and what can be made of what is in it. */
void bookSheets(Region& region, Bench& bench, std::vector<Sheet>& all)
{
	Region* r = &region;
	Bench* b = &bench;
	const Magic& magic = region.magic();
	constexpr int Each = 8;
	bench.books %= (kSchools + Each - 1) / Each;
	Sheet shelf{Shelf, "An evening each, and 18 coins for a book you have not opened before.", {}};
	for (int g = bench.books * Each; g < kSchools && g < (bench.books + 1) * Each; ++g)
	{
		const School school = static_cast<School>(g);
		const float k = magic.known[g];
		shelf.list.push_back({std::string("Read about ") + schoolName(school) + (k <= 0 ? "" : k < 15 ? ", which you have begun" : k < 45 ? ", which you know something of" : ", though the books have no more to tell you"), [r, school] { return r->study(school); }});
	}
	shelf.list.push_back({"Look at the other books", [b] { ++b->books; b->next = Shelf; return said(""); }});
	keep(all, std::move(shelf));

	Sheet made{"Make up a spell", "It takes until dawn, and it may not hold.", {}};
	for (int x = 0; x < kSchools; ++x)
	{
		for (int y = x; y < kSchools && made.list.size() < 9; ++y)
		{
			const School p = static_cast<School>(x), q = static_cast<School>(y);
			if (!region.inventRefusal(p, q).empty()) { continue; }
			const std::string name = spellName(p, q);
			made.list.push_back({name + ", out of " + schoolName(p) + (p == q ? " alone" : std::string(" and ") + schoolName(q)), [r, p, q, name] { return r->invent(p, q, name); }});
		}
	}
	keep(all, std::move(made));
}
}

namespace
{
const char* wayTo(const Hall& from, const Hall& to) { return to.gx > from.gx ? "east" : to.gx < from.gx ? "west" : to.gy > from.gy ? "south" : "north"; }

/** What was carried out of the old places, to read again or to sell. */
void spoilSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Depths& w = region.depths();
	Sheet sheet{"What you brought back", "", {}};
	for (size_t m = 0; m < w.delves.size(); ++m)
	{
		for (size_t i = 0; i < w.delves[m].relics.size() && sheet.list.size() < 8; ++i)
		{
			const Relic& q = w.delves[m].relics[i];
			if (q.held != Held::Carried || q.kind == RelicKind::Key) { continue; }
			const int id = relicId(static_cast<int>(m), static_cast<int>(i));
			const std::string name = region.relicName(id);
			sheet.list.push_back({"Look at " + name, [r, id] { return r->readRelic(id); }});
			if (w.inside < 0 && !region.playerOutside()) { sheet.list.push_back({"Sell " + name, [r, id] { return r->sellRelic(id); }}); }
		}
	}
	sheet.note = "Somebody's family may still be looking for some of it.";
	keep(all, std::move(sheet));
}

void insideSheets(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Depths& w = region.depths();
	const int mark = w.inside, at = w.at;
	const Delve& d = w.delves[static_cast<size_t>(mark)];
	const Hall& hall = d.halls[static_cast<size_t>(at)];
	Sheet here{hallName(hall.kind), region.hallText() + (w.light > 0 ? " You have light for another " + std::to_string((w.light + 9) / 10 * 10) + " minutes." : " You have no torches left."), {}};
	for (const Missing& m : w.missing)
	{
		if (m.delve == mark && m.hall == at && m.until > 0) { here.list.push_back({m.dead ? "Cover the body" : "Get them out from under the stones", [r] { return r->freeTrapped(); }}); break; }
	}
	here.list.push_back({"Search every corner, for half an hour", [r] { return r->search(); }});
	for (size_t i = 0; i < d.relics.size() && here.list.size() < 6; ++i)
	{
		const Relic& q = d.relics[i];
		if (q.hall != at || q.hidden || q.held != Held::There) { continue; }
		const int id = relicId(mark, static_cast<int>(i));
		if (q.kind == RelicKind::Stone) { here.list.push_back({"Read the words in the stone", [r, id] { return r->readRelic(id); }}); }
		else { here.list.push_back({"Take " + region.relicName(id), [r, id] { return r->take(id); }}); }
	}
	for (size_t i = 0; i < d.gaps.size() && here.list.size() < 8; ++i)
	{
		const Gap& g = d.gaps[i];
		if (!g.shut || g.kind == GapKind::Hidden || (g.a != at && g.b != at)) { continue; }
		const int gap = static_cast<int>(i);
		const std::string way = wayTo(hall, d.halls[static_cast<size_t>(g.a == at ? g.b : g.a)]);
		bool key = false;
		for (const Relic& q : d.relics) { key = key || (q.kind == RelicKind::Key && q.look == gap && q.held == Held::Carried); }
		here.list.push_back({g.kind == GapKind::Rubble ? "Clear the stones from the way " + way : key ? "Unlock the door to the " + way : "Try to force the door to the " + way, [r, gap] { return r->force(gap); }});
	}
	here.list.push_back({"Go back out the way you came", [r] { return r->leaveDeep(); }});
	keep(all, std::move(here));
	spoilSheet(region, all);
}
}

namespace
{
const char* chanceOf(float p) { return p >= 0.7f ? "you will probably manage it" : p >= 0.42f ? "it could go either way" : p >= 0.15f ? "the odds are against you" : "you would be lucky to come home"; }

std::string hoursOf(int minutes) { const int h = std::max(1, (minutes + 30) / 60); return std::to_string(h) + (h == 1 ? " hour" : " hours"); }

/** What somebody will pay to be rid of, and whatever has a name of its own. There and back from town. */
void huntSheets(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Wilds& w = region.wilds();
	struct Prey { const Band* band; float coin; int minutes; };
	std::vector<Prey> prey;
	for (const Band& b : w.bands)
	{
		float coin = 0;
		for (const Bounty& q : w.bounties) { if (q.band == b.id) { coin += q.coin; } }
		const int minutes = region.huntMinutes(b.id, Way::Fight);
		// Everybody can find a deer. The rest has to be worth talking about.
		const bool talked = coin > 0 || b.legend >= 0, game = b.kind == Beast::Deer || b.kind == Beast::Boar;
		if ((talked || game) && minutes > 0 && minutes <= 1000) { prey.push_back({&b, talked ? coin + 1 : 0, minutes}); }
	}
	std::sort(prey.begin(), prey.end(), [](const Prey& a, const Prey& b) { return (a.coin > 0) != (b.coin > 0) ? a.coin > 0 : a.minutes < b.minutes; });
	int shown = 0, tame = 0;
	for (const Prey& q : prey)
	{
		const Band& b = *q.band;
		if ((q.coin <= 0 && ++tame > 1) || ++shown > 3) { continue; }
		const bool named = b.legend >= 0 && b.legend < static_cast<int>(w.legends.size()), bad = dangerous(b.kind);
		const std::string name = named ? w.legends[static_cast<size_t>(b.legend)] : beastGroup(b.kind, b.count);
		Sheet hunt{"Hunt " + name, (named ? "It is " + beastGroup(b.kind, b.count) + ", " : "Last seen ") + region.beastPlace(b.id, region.playerTown()) + "." + (q.coin > 1 ? " There are " + coins(q.coin - 1) + " for whoever ends it." : ""), {}};
		const int32_t id = b.id;
		const int fee = monstrous(b.kind) ? 40 : 15;
		if (trail::leaves(b.kind))
		{
			Doing go{"Follow the tracks yourself, for as long as it takes", [] { return DeedResult{true, "You ask where they were last seen, and which way the prints went. The rest is up to your own eyes."}; }};
			go.quarry = id;
			hunt.list.push_back(std::move(go));
		}
		auto offer = [&](Way how, const char* label, int help)
		{
			hunt.list.push_back({std::string(label) + (help ? std::string(help == 1 ? " with one other, for " : " with three others, for ") + coins(static_cast<float>(fee * help)) : std::string(" alone")) + ": " + hoursOf(region.huntMinutes(id, how)) + ", and " + chanceOf(region.odds(id, how, help)), [r, id, how, help] { return r->hunt(id, how, help); }});
		};
		for (const auto& [how, label] : {std::pair<Way, const char*>{Way::Stalk, b.count > 1 ? "Stalk them" : "Stalk it"}, {Way::Trap, "Lay a trap"}, {Way::Fight, bad ? (b.count > 1 ? "Face them" : "Face it") : "Run them down"}})
		{
			offer(how, label, 0);
			offer(how, label, bad ? 3 : 1);
		}
		keep(all, std::move(hunt));
		Sheet win{"Win over " + name, "Go back day after day, until one comes home with you. A rope is quicker, and it will not forget.", {}};
		for (const auto& [how, label] : {std::pair<Manner, const char*>{Manner::Bait, "Bring food"}, {Manner::Patience, "Sit and wait"}, {Manner::Rope, "Use a rope"}})
		{
			const Manner way = how;
			if (region.approachRefusal(id, way).empty()) { win.list.push_back({std::string(label) + ": " + hoursOf(region.huntMinutes(id, Way::Stalk)) + ", and " + chanceOf(region.approachOdds(id, way)), [r, id, way] { return r->approach(id, way); }, way == Manner::Rope}); }
		}
		if (region.eggRefusal(id).empty()) { win.list.push_back({std::string("Climb to the nest for an egg, and ") + chanceOf(region.eggOdds(id)), [r, id] { return r->takeEgg(id); }}); }
		keep(all, std::move(win));
	}
}

/** Rising in a power, leading it, or selling it out. */
void powerSheets(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Powers& w = region.powers();
	if (w.mine < 0) { return; }
	const Power& mine = w.list[static_cast<size_t>(w.mine)];
	const int here = region.playerTown();
	Sheet rise{capital(mine.name), "You are " + std::string(w.rank == Leader ? "their " : "a ") + rankName(mine.kind, w.rank) + ". There are " + std::to_string(mine.members) + " of you, and " + coins(mine.coin) + " in the chest.", {}};
	if (w.rank == RightHand) { rise.list.push_back({"Challenge for the lead", [r] { return r->challenge(); }, true}); }
	if (w.rank >= Captain && w.rank < Leader)
	{
		for (const Scheme& s : w.schemes)
		{
			if (s.by != w.mine || s.betrayed || s.town < 0 || s.town >= region.size()) { continue; }
			const int32_t id = s.id;
			rise.list.push_back({"Warn them: " + std::string(plotName(s.plot)) + ", in " + region.town(s.town).name() + (s.foe >= 0 ? ", against " + w.list[static_cast<size_t>(s.foe)].name : ""), [r, id] { return r->betray(id); }, true});
		}
	}
	keep(all, std::move(rise));
	if (w.rank != Leader) { return; }

	// Orders are for the town where they are given. Two rivals at most, the worst first.
	std::vector<int> foes;
	for (size_t i = 0; i < w.list.size(); ++i) { if (static_cast<int>(i) != w.mine && w.list[i].standing) { foes.push_back(static_cast<int>(i)); } }
	std::sort(foes.begin(), foes.end(), [&w](int a, int b) { const float x = w.stance(w.mine, a), y = w.stance(w.mine, b); return x != y ? x < y : a < b; });
	auto offer = [&](Sheet& to, Plot plot, int foe, bool dark)
	{
		const Order o{plot, here, foe};
		if (region.chance(o).empty())
		{
			const float fee = region.cost(o);
			to.list.push_back({std::string(plotName(plot)) + (fee > 0 ? ", for " + coins(fee) : ""), [r, o] { return r->order(o); }, dark});
		}
	};
	Sheet town{"Orders for " + region.town(here).name(), "Somebody will see to it within a few days.", {}};
	for (const Plot p : {Plot::Alms, Plot::Feast, Plot::Recruit, Plot::Buyout, Plot::Strike}) { offer(town, p, -1, false); }
	for (const Plot p : {Plot::Bribe, Plot::Racket, Plot::Raid, Plot::Seize, Plot::Topple}) { offer(town, p, -1, true); }
	keep(all, std::move(town));
	for (size_t i = 0; i < foes.size() && i < 2; ++i)
	{
		const float feel = w.stance(w.mine, foes[i]);
		Sheet against{"Orders about " + w.list[static_cast<size_t>(foes[i])].name, feel < -40 ? "They hate you." : feel < -10 ? "They don't trust you." : feel < 20 ? "They leave you alone, and you them." : "They are friends, for now.", {}};
		offer(against, Plot::Truce, foes[i], false);
		offer(against, Plot::Pact, foes[i], false);
		for (const Plot p : {Plot::Slander, Plot::Burn, Plot::Beating, Plot::Murder}) { offer(against, p, foes[i], true); }
		keep(all, std::move(against));
	}
}

/** The dying queen, the two houses, and what one person can do about it. */
void crownSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Strife& w = region.strife();
	const int here = region.playerTown();
	if (w.reign == Reign::Settled) { return; }
	const float lean = region.crownLean(here);
	const std::string near = w.reign == Reign::War ? "It is war." : w.heat > 70 ? "One more insult would do it." : w.heat > 50 ? "Everybody is waiting for something to happen." : w.heat > 30 ? "It is uneasy, but holding." : "It is quiet, for now.";
	Sheet crown{"The Queen's crown", near + " " + region.town(here).name() + (std::fabs(lean) < 15 ? " has not made up its mind." : std::string(std::fabs(lean) > 50 ? " is" : " leans") + " for " + causeName(lean < 0 ? 0 : 1) + "."), {}};
	crown.list.push_back({"Ask for the latest word", [r, here] {
		std::string text;
		const Strife& s = r->strife();
		int told = 0;
		for (size_t i = s.words.size(); i-- > 0 && told < 3;) { if (s.words[i].town < 0 || s.words[i].town == here) { text += (told++ ? " " : "") + s.words[i].text; } }
		return said(text.empty() ? "Nobody has heard anything new." : text); }});
	for (const Cause c : {Cause::Valcourt, Cause::Ysmere, Cause::Peace}) { crown.list.push_back({"Stand up in the square and speak for " + std::string(c == Cause::Peace ? "peace" : causeName(static_cast<int>(c))), [r, c] { return r->speakFor(c); }}); }
	for (const Cause c : {Cause::Valcourt, Cause::Ysmere}) { crown.list.push_back({"Give 50 coins to " + std::string(causeName(static_cast<int>(c))) + ", quietly", [r, c] { return r->fund(c, 50); }}); }
	keep(all, std::move(crown));
}

/** Who they were before this, for somebody who has done nothing yet. */
// The night the Lantern Spire went out. Nothing here until it does, and nothing again once it is lit.
void spireSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const Vigil& v = region.vigil();
	if (v.lit()) { return; }
	const bool known = v.stage >= SpireStage::Known;
	const int here = region.playerTown();
	Sheet spire{"The Lantern Spire is dark", region.spireHint(), {}};
	for (int t = 0; t < region.size(); ++t) { if (const std::string b = region.spireBlame(t); !b.empty()) { spire.note += " " + b; } }
	if (const std::string no = region.spireRefusal(); no.empty()) { spire.list.push_back({"Climb the Spire", [r] { return r->climbSpire(); }}); } else { spire.note += " " + no; }
	for (Id i : region.spireLost()) { if (!known) { spire.list.push_back({"Ask " + region.town(here).fullName(i) + ", who is missing something", [r, i] { return r->askSpire(i); }}); } }
	spire.list.push_back({"What you know so far", [r] { std::string text; for (const SpireNote& n : r->vigil().notes) { text += (text.empty() ? "" : " ") + n.text; } return said(text); }});
	if (v.stage == SpireStage::Known) { spire.list.push_back({"Leave it dark", [r] { return r->leaveDark(); }, true}); }
	keep(all, std::move(spire));
	if (!known) { return; }
	Sheet give{"What the Spire could burn", "It wants one whole memory, and whoever gives it loses it for good. Or twelve people could each give something small: " + std::to_string(v.willing.size()) + " have said yes, from " + std::to_string(region.smallTowns()) + " of " + std::to_string(kSmallTowns) + " towns.", {}};
	if (static_cast<int>(v.willing.size()) >= kSmallNeed) { give.list.push_back({"Bring everybody up the stair", [r] { return r->lightTogether(); }}); }
	if (const std::string offer = region.offerText(); !offer.empty())
	{
		give.note += " A friend has offered. " + offer;
		give.list.push_back({"Go up with your friend, and let them", [r] { return r->takeOffer(); }, true});
		give.list.push_back({"Tell your friend no", [r] { return r->refuseOffer(); }});
	}
	for (int32_t soul : region.spireDear())
	{
		for (int t = 0; t < region.size(); ++t) { for (const Person& p : region.town(t).people()) { if (p.soul == soul && p.alive && !p.visitor) { give.list.push_back({"Give up " + region.town(t).fullName(p.id) + ", and never know them again", [r, soul] { return r->giveOwn(soul); }, true}); } } }
	}
	if (give.list.size() > 9) { give.list.resize(9); }
	keep(all, std::move(give));
}

// A black dog follows somebody who is in danger. Nothing here unless one does.
void dogSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	if (region.omen().state != DogState::Near) { return; }
	const std::string no = region.dogRefusal();
	Sheet dog{"A black dog", region.omen().opening + " " + region.dogText() + (no.empty() ? "" : " " + no), {}};
	for (char& c : dog.note) { if (c == '\n') { c = ' '; } }
	if (no.empty())
	{
		dog.list.push_back({"Follow the dog", [r] { return r->followDog(); }});
		if (region.omen().soul != kPlayerSoul)
		{
			dog.list.push_back({"Tell them to be careful", [r] { return r->warnDog(); }});
			dog.list.push_back({"Stay with them tonight", [r] { return r->stayBy(); }});
		}
	}
	keep(all, std::move(dog));
}

// What the player has been asked to, and what they have said they will do.
void promiseSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	Sheet sheet{"People and promises", "", {}};
	for (int32_t id : region.outingsOpen())
	{
		const Outing& o = *region.nearness().find(id);
		const std::string name = person(region.at(o.town), o.who).given;
		if (sheet.list.size() > 6) { break; }
		sheet.note += (sheet.note.empty() ? "" : " ") + region.outingText(id);
		if (region.outingRefusal(id).empty()) { sheet.list.push_back({"Go and meet " + name, [r, id] { return r->keepOuting(id); }}); }
		if (o.state == OutingState::Asked) { sheet.list.push_back({"Tell " + name + " you will", [r, id] { return r->answerOuting(id, true); }}); }
		sheet.list.push_back({"Tell " + name + " you can't", [r, id] { return r->answerOuting(id, false); }});
	}
	const std::vector<NearNote>& notes = region.nearness().notes;
	if (!notes.empty() && !sheet.list.empty() && region.now() / kDay - notes.back().day < 4) { sheet.note += " " + notes.back().text; }
	keep(all, std::move(sheet));
}

void startSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const int here = region.playerTown();
	if (region.life().origin != Origin::Count || here < 0) { return; }
	const Town& town = region.town(here);
	const Person& me = town.people()[static_cast<size_t>(town.player())];
	Sheet past{"Who were you?", "Everybody here has a life already. Choose what yours has been.", {}};
	for (int k = 0; k < static_cast<int>(Origin::Count) && past.list.size() < 9; ++k)
	{
		Start s;
		s.origin = static_cast<Origin>(k); s.folk = me.folk; s.female = me.female; s.loves = !me.female; s.town = static_cast<int16_t>(here);
		s.age = k == static_cast<int>(Origin::Household) ? 32 : std::clamp(town.age(me), 22, 30);
		if (region.beginRefusal(s).empty()) { past.list.push_back({originName(s.origin), [r, s] { const DeedResult done = r->begin(s); return done.ok ? said(done.text + " " + r->life().odd) : done; }}); }
	}
	keep(all, std::move(past));
}

/** The war, when it has come to where they are. */
void warSheet(Region& region, std::vector<Sheet>& all)
{
	Region* r = &region;
	const int here = region.playerTown();
	const std::string now = region.warText(here);
	if (region.strife().reign != Reign::War && now.empty()) { return; }
	Sheet war{"The war", now.empty() ? "It has not come here yet." : now, {}};
	war.list.push_back({"Ask about the armies", [r] { return said(r->hostText(0) + " " + r->hostText(1)); }});
	for (const WarDeed k : region.warDeeds())
	{
		// A battle in the open is fought by standing in it, and so is one on the wall, for those who live behind it.
		if (const Clash* c = region.campaign().clash(here); c && (!c->storm || region.campaign().sworn != c->side) && (k == WarDeed::Line || k == WarDeed::Bow || k == WarDeed::Stretcher))
		{
			if (region.joinRefusal(k).empty()) { war.list.push_back({warDeedName(k), [r, k] { return r->joinBattle(k); }}); }
			continue;
		}
		if (war.list.size() < 9 && region.warRefusal(k).empty()) { war.list.push_back({warDeedName(k), [r, k] { return r->warDeed(k); }, k == WarDeed::OpenGate || k == WarDeed::Leave}); }
	}
	keep(all, std::move(war));
}
}

std::vector<Sheet> doingsWith(Region& region, Id who, Id other)
{
	std::vector<Sheet> all;
	const int here = region.playerTown();
	if (here < 0 || region.playerOutside() || region.depths().inside >= 0) { return all; }
	Town& town = region.at(here);
	if (who < 0 || who >= static_cast<Id>(town.people().size()) || who == town.player()) { return all; }
	const Person &p = person(town, who), &me = person(town, town.player());
	const int age = town.age(p);
	const bool adult = age >= 18;
	const std::string name = p.given;
	Region* r = &region;  // towns may move about in memory, so look them up again each time

	auto ask = [r, here, who](Topic topic, Id about) { return [r, here, who, topic, about] { return said(r->at(here).talk(who, topic, about)); }; };
	auto deed = [r, here, who](Deed d, Id about = None, int much = 0) { return [r, here, who, d, about, much] { return r->at(here).deed(d, who, about, much); }; };
	const bool speakable = other >= 0 && other != who && other != town.player() && other < static_cast<Id>(town.people().size());

	Sheet life{"Ask about them", "", {}};
	life.list = {{"Who are you?", ask(Topic::Self, None)}, {"Your work", ask(Topic::Work, None)}, {"Your family", ask(Topic::Family, None)}, {"How are you?", ask(Topic::Feelings, None)}, {"Any news?", ask(Topic::News, None)},
		{"What do you want from life?", ask(Topic::Dream, None)}};
	if (speakable) { life.list.push_back({"What about " + person(town, other).given + "?", ask(Topic::About, other)}); }
	life.list.push_back({"Goodbye", ask(Topic::Farewell, None)});
	keep(all, std::move(life));

	keep(all, {"Ask about the world", "", {{"This town", ask(Topic::Town, None)}, {"Who runs things here?", ask(Topic::Power, None)}, {"Anything dangerous out there?", ask(Topic::Wilds, None)}, {"Any old places near here?", ask(Topic::Depths, None)},
		{"Do you believe in magic?", ask(Topic::Magic, None)}, {"What should I go and see?", ask(Topic::Sights, None)}, {"Tell me an old story", ask(Topic::Past, 0)}, {"Tell me another old story", ask(Topic::Past, 1)}}});
	keep(all, {"Ask what they think", "", {{"Will there be a war?", ask(Topic::Crown, None)}, {"Who do you pray to?", ask(Topic::Faith, None)}, {"Tell me about your people", ask(Topic::Peoples, None)}, {"Is there much crime here?", ask(Topic::Law, None)}, {"How do you do things here?", ask(Topic::Customs, None)}, {"What do you like?", ask(Topic::Tastes, None)}, {"What of the Five Hands?", ask(Topic::Hands, None)}, {"Do you keep any animals?", ask(Topic::Pets, None)}}});

	// What a friend asks of the player, what they want from life, and what they only say once.
	if (region.vigil().stage != SpireStage::Lit)
	{
		Sheet spire{"The Spire, and " + name, region.strangerText(who), {{"Ask about the Spire", [r, who] { return r->askSpire(who); }}}};
		if (region.smallRefusal(who).empty()) { spire.list.push_back({"Ask them to give it something small", [r, who] { return r->askSmall(who); }}); }
		if (!region.strangerText(who).empty()) { spire.list.push_back({"Ask who they are to you", [r, who] { return r->meetAgain(who); }}); }
		keep(all, std::move(spire));
	}
	Sheet near{"Closer to " + name, town.quirk(p, 0) + ".", {}};
	if (const std::string want = region.hopeText(who); !want.empty() && town.findRel(who, town.player())) { near.note += " " + want; }
	if (age >= 16)
	{
		for (int32_t id : region.outingsOpen())
		{
			const Outing& o = *region.nearness().find(id);
			if (o.who != who || o.town != here) { continue; }
			near.note = region.outingText(id) + " " + near.note;
			if (region.outingRefusal(id).empty()) { near.list.push_back({"Go with them now", [r, id] { return r->keepOuting(id); }}); }
			if (o.state == OutingState::Asked) { near.list.push_back({"Say you will", [r, id] { return r->answerOuting(id, true); }}); }
			near.list.push_back({o.state == OutingState::Asked ? "Not this time" : "Say you can't after all", [r, id] { return r->answerOuting(id, false); }});
		}
		near.list.push_back({"Ask what is on their mind", [r, who] { return r->confide(who); }});
		for (const HopeWay& h : region.hopeWays(who))
		{
			if (near.list.size() < 7) { near.list.push_back({h.label, [r, who, h] { return r->helpHope(who, h.way, h.other); }}); }
		}
		for (const auto& [kindOf, label] : {std::pair<OutingKind, const char*>{OutingKind::Supper, "Ask them to supper"}, {OutingKind::Drink, "Ask them for a drink"}, {OutingKind::Walk, "Ask them for a walk"}})
		{
			const OutingKind k = kindOf;
			if (near.list.size() < 9 && region.alongRefusal(who, k).empty()) { near.list.push_back({label, [r, who, k] { return r->askAlong(who, k); }}); }
		}
	}
	keep(all, std::move(near));
	Sheet trust{"What " + name + " told you", "You have told nobody.", {}};
	for (size_t i = 0; speakable && i < region.nearness().told.size(); ++i)
	{
		const Confidence& q = region.nearness().told[i];
		const int which = static_cast<int>(i);
		if (q.soul != p.soul || trust.list.size() >= 4 || !region.betrayRefusal(which, other).empty()) { continue; }
		if (trust.list.empty()) { trust.note = q.text; } else { trust.note += " " + q.text; }
		trust.list.push_back({std::string(trust.list.empty() ? "Repeat the first thing to " : "Repeat the next thing to ") + person(town, other).given, [r, which, other] { return r->betray(which, other); }, true});
	}
	keep(all, std::move(trust));

	// The old places, and the road there.
	if (adult)
	{
		const std::vector<Id>& with = region.company();
		const bool comes = region.companyTown() == here && std::find(with.begin(), with.end(), who) != with.end();
		Sheet road{"Out of town", comes ? name + " will come with you when you walk out of town." : "They walk with you, go down into the old places with you, and fight beside you.", {}};
		if (comes) { road.list.push_back({"Tell them not to wait", [r, who] { return r->sendBack(who); }}); }
		else if (with.size() < 3 || region.companyTown() != here) { const float fee = region.companyFee(who); road.list.push_back({fee > 0 ? "Ask them to come with you, for " + coins(fee) : "Ask them to come with you", [r, who] { return r->askAlong(who); }}); }
		keep(all, std::move(road));
	}

	Sheet kind{"Be kind", "", {}};
	kind.list = {{"Pay a compliment", deed(Deed::Compliment)}, {"Tell a joke", deed(Deed::Joke)}, {"Give 10 coins", deed(Deed::Gift, None, 10)}, {"Give 50 coins", deed(Deed::Gift, None, 50)}, {"Help with their work", deed(Deed::HelpWork)}, {"Ask for a job", deed(Deed::AskWork)}};
	if (adult) { kind.list.push_back({"Flirt", deed(Deed::Flirt)}); }
	kind.list.push_back({"Apologise", deed(Deed::Apologise)});
	if (adult) { kind.list.push_back({"Ask them to be sworn kin", [r, who] { return r->swearKin(who); }}); }
	keep(all, std::move(kind));

	Sheet cruel{"Be cruel", "People who see it will remember.", {}};
	cruel.list = {{"Insult", deed(Deed::Insult), true}, {"Threaten", deed(Deed::Threaten), true}, {"Start a fight", [r, who] { return r->squareUp(who); }, true}};
	if (speakable) { cruel.list.push_back({"Spread a lie about " + person(town, other).given, deed(Deed::Rumour, other), true}); }
	keep(all, std::move(cruel));

	// What the two of them are to each other.
	Sheet close{"Between you and " + name, "", {}};
	auto court = [r, who](Suit what) { return [r, who, what] { return r->suit(what, who); }; };
	if (me.partner == who)
	{
		close.list.push_back({"Spend the evening together", court(Suit::Evening)});
		if (me.bond == Bond::Courting) { close.list.push_back({"Propose marriage", court(Suit::Propose)}); }
		close.list.push_back({"Part ways", court(Suit::PartWays), true});
	}
	else if (me.partner < 0 && region.loveTown() < 0 && adult && town.age(me) >= 18 && !p.visitor) { close.list.push_back({"Ask to walk out together", court(Suit::AskOut)}); }
	if (town.playersChild(who) && age >= 7) { close.list.push_back({"Teach them your trade", [r, here, who] { return r->at(here).teach(who); }}); }
	if (const Id shop = town.playerShop(); shop >= 0 && age >= 14 && !p.visitor)
	{
		if (p.business == shop) { close.list.push_back({"Let them go from your shop", [r, here, who] { return r->at(here).dismiss(who); }, true}); }
		else { close.list.push_back({"Offer them work in your shop", [r, here, who] { return r->at(here).offerWork(who); }}); }
	}
	for (int32_t id : region.jobsHere())
	{
		const Job& j = *region.guilds().find(id);
		const Id shop = j.kind == JobKind::Steal && j.town == here && j.place >= 0 ? town.places()[static_cast<size_t>(j.place)].business : None;
		if (close.list.size() < 6 && ((j.target == p.soul && (j.kind == JobKind::Kill || j.kind == JobKind::Curse)) || (shop >= 0 && town.businesses()[static_cast<size_t>(shop)].owner == who))) { close.list.push_back({"Warn them about the contract", [r, id] { return r->warnOf(id); }}); }
	}
	if (const HandMember* m = region.guilds().member(p.soul); m && hiddenHand(m->hand) && !region.handPeople(m->hand).empty() && close.list.size() < 7) { close.list.push_back({std::string("Tell the watch they belong to ") + handName(m->hand), [r, who] { return r->turnIn(who); }, true}); }
	if (p.faction >= 0 && adult)
	{
		if (region.powers().mine == p.faction) { close.list.push_back({"What needs doing?", [r, who] { return r->askTask(who); }}); }
		// Outlaws keep it quiet until they like somebody.
		else if (const Rel* k = town.findRel(who, town.player()); region.powers().list[static_cast<size_t>(p.faction)].kind != PowerKind::Outlaw || (k && k->affection * 0.7f + k->trust * 0.5f > 6)) { close.list.push_back({"Ask to join " + region.powers().list[static_cast<size_t>(p.faction)].name, [r, who] { return r->askToJoin(who); }}); }
	}
	for (const Colony& c : region.realm().list)
	{
		if (c.town == here || !adult || p.visitor || close.list.size() > 5) { continue; }
		const int n = region.colonyOf(c.town);
		close.list.push_back({"Ask them to come and live in " + region.sites()[static_cast<size_t>(c.town)].name, [r, n, who] { return r->invite(n, who); }});
	}
	const Magic& magic = region.magic();
	const Rel* thinks = town.findRel(who, town.player());
	if (const Mage* g = magic.find(p.soul); g && (g->renown == Renown::Known || (thinks && thinks->affection * 0.6f + thinks->trust * 0.6f > 38))) { close.list.push_back({"Ask to be taught magic", [r, who] { return r->learnFrom(who); }}); }
	for (const auto& [gift, label] : {std::pair<School, const char*>{School::Mend, "Mend them by magic"}, {School::Sight, "Look into their heart by magic"}, {School::Curse, "Curse them"}})
	{
		if (magic.known[static_cast<int>(gift)] <= 0 || (gift == School::Curse && age < 16)) { continue; }
		const School g = gift;
		close.list.push_back({label, [r, who, g] { return r->cast(g, who); }, g == School::Curse, static_cast<int>(g), static_cast<int>(g), who});
	}
	for (size_t i = 0; i < magic.spells.size(); ++i)
	{
		const Spell& s = magic.spells[i];
		const int spell = static_cast<int>(i);
		auto onPeople = [](School g) { return g == School::Mend || g == School::Sight || g == School::Curse; };
		if (onPeople(s.a) || onPeople(s.b)) { close.list.push_back({"Cast " + s.name + " on them", [r, spell, who] { return r->castSpell(spell, who); }, s.a == School::Curse || s.b == School::Curse, static_cast<int>(s.a), static_cast<int>(s.b), who}); }
	}
	keep(all, std::move(close));

	Sheet present{"Give them something", "", {}};
	const int32_t today = static_cast<int32_t>(region.now() / kDay);
	const std::vector<Delve>& old = region.depths().delves;
	for (size_t m = 0; m < old.size(); ++m)
	{
		for (size_t i = 0; i < old[m].relics.size() && present.list.size() < 4; ++i)
		{
			const Relic& q = old[m].relics[i];
			if (q.held != Held::Carried || q.kind == RelicKind::Key) { continue; }
			const int32_t id = relicId(static_cast<int>(m), static_cast<int>(i));
			present.list.push_back({capital(region.relicName(id)) + (q.house >= 0 && q.house == p.house ? ", which was their family's" : ""), [r, id, who] { return r->giveRelic(id, who); }});
		}
	}
	for (const bool made : {true, false})  // what was made by hand comes first
	{
		for (const Thing& t : region.craft().things)
		{
			if (finished(t.form) != made || present.list.size() > 8) { continue; }
			const int32_t id = t.id;
			present.list.push_back({capital(thingName(t, today)), [r, id, who] { return r->giveThing(id, who); }});
		}
	}
	keep(all, std::move(present));
	Sheet law{"Ask about a crime", "", {}};
	for (const Case& k : region.justice().list)
	{
		if (k.town != here || k.stage != CaseStage::Open || law.list.size() >= 8) { continue; }
		const Event* e = town.findEvent(k.event);
		if (!e) { continue; }
		const int32_t id = k.id;
		law.list.push_back({town.describe(*e, None), [r, id, who] { return r->question(id, who); }});
		if (region.proof(id, who) >= 0.35f) { law.list.push_back({"Accuse them of it, at the watch house", [r, id, who] { return r->accuse(id, who); }, true}); }
	}
	keep(all, std::move(law));
	return all;
}

std::vector<Sheet> doingsHere(Region& region, int landmark, Id plot, Bench* bench)
{
	std::vector<Sheet> all;
	Region* r = &region;
	const int here = region.playerTown();
	if (here < 0) { return all; }
	if (region.depths().inside >= 0) { insideSheets(region, all); return all; }
	Town& town = region.at(here);
	const Person& me = person(town, town.player());
	const bool outside = region.playerOutside();

	if (landmark >= 0 && landmark < static_cast<int>(region.landmarks().size()))
	{
		Sheet sight{region.landmarks()[static_cast<size_t>(landmark)].name, "", {{"Look at it", [r, landmark] { return said(r->landmarkText(landmark)); }}}};
		if (!region.landmarkPast(landmark).empty()) { sight.list.push_back({"Remember what is said of it", [r, landmark] { return said(r->landmarkPast(landmark)); }}); }
		if (outside && landmark < static_cast<int>(region.depths().delves.size()))
		{
			sight.note = region.delveText(landmark);
			sight.list.push_back({"Go inside, with six torches for 12 coins", [r, landmark] { return r->enter(landmark, 0, 6); }});
			sight.list.push_back({"Go inside without a light", [r, landmark] { return r->enter(landmark, 0, 0); }});
		}
		keep(all, std::move(sight));
	}

	if (!outside && plot >= 0 && plot < static_cast<Id>(town.places().size()) && !town.places()[static_cast<size_t>(plot)].built) { plotSheets(region, plot, all); }
	else if (!outside && me.act.place >= 0) { roomSheet(region, me.act.place, all); }
	if (outside && region.companyOut())
	{
		Sheet with{"Those with you", "", {}};
		for (const Id who : region.company())
		{
			const Person& p = region.town(region.companyTown()).people()[static_cast<size_t>(who)];
			with.note += (with.note.empty() ? "" : " ") + p.given + (p.injury > 0.6f ? " is badly hurt." : p.injury > 0.25f ? " is hurt." : " is all right.");
			with.list.push_back({"Send " + p.given + " home", [r, who] { return r->sendBack(who); }});
		}
		keep(all, std::move(with));
	}
	if (outside) { foundSheet(region, all); }
	colonySheets(region, all);

	if (!outside && me.act.place >= 0 && me.act.place < static_cast<Id>(town.places().size()))
	{
		const Place& at = town.places()[static_cast<size_t>(me.act.place)];
		const Id place = at.id;
		Sheet spot{at.name, "", {}};
		if (at.kind == PlaceKind::House && at.usable())
		{
			const bool mine = town.playerHome() == place;
			if (mine) { spot.note = town.hearth().bought ? "Your own house." : "You rent this house."; spot.list.push_back({"Sleep until morning", [r, here] { return r->at(here).sleepAtHome(); }}); }
			if (!mine && at.household < 0) { spot.note = "It stands empty."; spot.list.push_back({"Rent it, for " + coins(town.homeRent(place)) + " a week", [r, place] { return r->takeHome(place, false); }}); }
			if ((mine && !town.hearth().bought) || (!mine && at.household < 0)) { spot.list.push_back({"Buy it, for " + coins(town.homePrice(place)), [r, place] { return r->takeHome(place, true); }}); }
			if (mine) { spot.list.push_back({"Give up this home", [r, here] { return r->at(here).leaveHome(); }, true}); }
		}
		if (at.kind == PlaceKind::Temple) { spot.list.push_back({"Ask for a blessing", [r] { return r->askBlessing(); }}); if (town.playerHome() >= 0) { spot.list.push_back({"Give a home to a child who has none", [r, here] { return r->at(here).adopt(); }}); } }
		if (at.business >= 0)
		{
			const Business& shop = town.businesses()[static_cast<size_t>(at.business)];
			const Id trade = shop.id;
			if (me.business == trade)
			{
				spot.note = "You work here.";
				spot.list.push_back({"Work a shift", [r, here] { return r->at(here).workShift(); }});
				spot.list.push_back({"Give up your job", [r, here] { return r->at(here).quitWork(); }, true});
			}
			if (town.playerShop() == trade)
			{
				spot.note = "Your own shop, with " + coins(shop.coin) + " in the strongbox.";
				spot.list.push_back({"Put 50 coins in the strongbox", [r, here] { return r->at(here).shopMoney(50); }});
				spot.list.push_back({"Take 50 coins out", [r, here] { return r->at(here).shopMoney(-50); }});
			}
			else if (!shop.civic)
			{
				if (town.playerShop() < 0) { spot.list.push_back({"Offer to buy the business, for " + coins(town.shopPrice(trade)), [r, here, trade] { return r->at(here).buyShop(trade); }}); }
				spot.list.push_back({"Steal from the strongbox", [r, here, place] { return r->at(here).deed(Deed::Steal, place); }, true});
			}
		}
		keep(all, std::move(spot));
	}

	Sheet self{"You", "", {}};
	const float purse = me.household >= 0 ? town.households()[static_cast<size_t>(me.household)].coin : 0.0f;
	self.note = town.fullName(me.id) + ". You have " + coins(purse) + ".";
	if (me.business >= 0) { self.note += " You work at " + town.businesses()[static_cast<size_t>(me.business)].name + "."; }
	if (const int home = region.homeTown(); home >= 0) { self.note += " You live in " + region.town(home).name() + "."; }
	if (me.injury > 0.1f) { self.note += me.injury > 0.5f ? " You are badly hurt." : " You are hurt."; }
	const Powers& powers = region.powers();
	if (powers.mine >= 0) { const Power& mine = powers.list[static_cast<size_t>(powers.mine)]; self.note += " You are sworn to " + mine.name + "."; }
	if (powers.task.kind != TaskKind::None) { self.note += " " + region.taskText(); }
	const std::string charge = region.chargeText();
	if (!charge.empty())
	{
		self.note += " " + charge;
		self.list.push_back({"Deny the charge", [r] { return r->answerCharge(Plea::Deny); }});
		self.list.push_back({"Confess to it", [r] { return r->answerCharge(Plea::Confess); }});
		self.list.push_back({"Pay to make it go away", [r] { return r->answerCharge(Plea::Pay); }});
	}
	if (region.life().dying) { self.note += region.life().returns ? " You are dying, and something tells you it is not the end." : " You are dying, and you know it."; }
	if (region.life().back > 0 && town.today() - region.life().backDay < 3) { self.note += " " + region.life().word; }
	if (region.life().dying || town.age(me) >= 45)
	{
		const bool returns = region.life().returns;
		self.list.push_back({returns ? "When you die, let somebody else carry on" : "When you die, get up again", [r, returns] { return r->setReturns(!returns); }});
		int offered = 0;
		for (const Heir& h : region.heirs())
		{
			if (h.soul == region.life().chosen || ++offered > 2) { continue; }
			const int32_t soul = h.soul;
			self.list.push_back({"Leave everything to " + region.town(h.town).people()[static_cast<size_t>(h.who)].given + ", " + h.how, [r, soul] { return r->nameHeir(soul); }});
			if (offered == 1) { self.list.push_back({"Hand your life over to " + region.town(h.town).people()[static_cast<size_t>(h.who)].given + " now", [r, soul] { return r->handOver(soul); }, true}); }
		}
	}
	if (powers.mine >= 0) { self.list.push_back({"Walk away from " + powers.list[static_cast<size_t>(powers.mine)].name, [r] { return r->leavePower(); }, true}); }
	self.list.push_back({"Think over what has happened lately", [r, here] {
		std::string text;
		const Town& t = r->town(here);
		int told = 0;
		for (size_t i = t.events().size(); i-- > 0 && told < 3;) { if (t.events()[i].weight >= 1) { text += (told++ ? ". " : "") + t.describe(t.events()[i]); } }
		return said(text.empty() ? "Nothing much." : text + "."); }});
	keep(all, std::move(self));
	spoilSheet(region, all);
	powerSheets(region, all);
	if (!outside) { startSheet(region, all); spireSheet(region, all); dogSheet(region, all); promiseSheet(region, all); huntSheets(region, all); }
	if (!outside || region.byArmy()) { warSheet(region, all); }
	if (!outside) { crownSheet(region, all); }
	if (const int32_t call = region.summons(); call >= 0)
	{
		Sheet trial{"Your trial", region.caseText(call) + " They will hear you between ten and six.", {}};
		auto plead = [r](Answer how) { return [r, how] { return r->standTrial(how); }; };
		trial.list = {{"Say it wasn't you", plead(Answer::Deny)}, {"Say it was you", plead(Answer::Confess)}, {"Slip them 80 coins", plead(Answer::Bribe), true}};
		keep(all, std::move(trial));
	}
	Sheet crimes{"Crimes here", "Look for what was left behind, then ask people where they were.", {}};
	for (size_t i = region.justice().list.size(); i-- > 0 && crimes.list.size() < 9;)
	{
		const Case& k = region.justice().list[i];
		const Event* e = k.town == here ? town.findEvent(k.event) : nullptr;
		const int32_t id = k.id;
		if (!e || outside || k.suspect == town.player()) { continue; }
		if (k.stage == CaseStage::Open && k.place >= 0) { crimes.list.push_back({"Look round: " + town.describe(*e, None), [r, id] { return r->examine(id); }}); }
		else if (k.stage == CaseStage::Charged && !k.spoken)
		{
			crimes.list.push_back({"Speak for " + town.fullName(k.suspect), [r, id] { return r->testify(id, false); }});
			if (crimes.list.size() < 9) { crimes.list.push_back({"Speak against " + town.fullName(k.suspect), [r, id] { return r->testify(id, true); }, true}); }
		}
	}
	keep(all, std::move(crimes));
	// Contracts. The Hands that hide have to be found in the tavern first.
	const Guilds& guilds = region.guilds();
	Sheet mine{"Your contracts", "What you have promised to do.", {}}, offers{"Contracts here", "Choose one to take it on.", {}};
	for (int32_t id : region.jobsHere())
	{
		const Job& j = *guilds.find(id);
		const bool dark = j.kind == JobKind::Kill || j.kind == JobKind::Steal;
		if (j.state == JobState::Taken)
		{
			const std::vector<std::string> ways = region.jobWays(id);
			for (size_t i = 0; i < ways.size() && mine.list.size() < 7; ++i)
			{
				const int way = static_cast<int>(i);
				if (region.jobRefusal(id, way).empty()) { mine.list.push_back({region.jobTitle(id) + ": " + ways[i], [r, id, way] { return r->workJob(id, way); }, dark}); }
			}
			if (mine.list.size() < 9) { mine.list.push_back({"Read it again: " + region.jobTitle(id), [r, id] { return said(r->jobText(id)); }}); }
		}
		else if (offers.list.size() < 8 && !outside)
		{
			const float pay = region.jobPay(id);
			offers.list.push_back({region.jobTitle(id) + (pay >= 1 ? ", for " + coins(pay) : std::string()), [r, id] { const std::string what = r->jobText(id); const DeedResult got = r->takeJob(id); return DeedResult{got.ok, got.ok ? what + " " + got.text : got.text}; }, dark});
		}
	}
	keep(all, std::move(mine));
	keep(all, std::move(offers));
	// Animals: the player's own, the ones left behind, and the ones for sale.
	const Animals& kept = region.kept();
	int drawn = 0;
	for (int32_t id : region.myAnimals())
	{
		const Animal& a = *kept.find(id);
		if (!(a.with || (a.town == here && !outside)) || ++drawn > 3) { continue; }
		Sheet one{a.name, region.animalText(id), {}};
		for (const auto& [care, label] : {std::pair<Care, const char*>{Care::Feed, "Feed it"}, {Care::Sit, "Sit with it"}, {Care::Train, "Train it"}, {Care::Strike, "Beat it until it obeys"}})
		{
			const Care what = care;
			if (region.careRefusal(id, what).empty()) { one.list.push_back({label, [r, id, what] { return r->careFor(id, what); }, what == Care::Strike}); }
		}
		if (kept.riding == id) { one.list.push_back({"Get down", [r] { return r->ride(-1); }}); }
		else if (region.rideRefusal(id).empty()) { one.list.push_back({"Ride it", [r, id] { return r->ride(id); }}); }
		if (a.with && !outside) { one.list.push_back({"Leave it here", [r, id] { return r->takeAlong(id, false); }}); }
		else if (!a.with && region.alongRefusal(id).empty()) { one.list.push_back({"Take it along", [r, id] { return r->takeAlong(id, true); }}); }
		if (region.speakRefusal().empty()) { one.list.push_back({"Ask what it thinks", [r, id] { return r->speakWith(id); }}); }
		one.list.push_back({"Let it go", [r, id] { return r->letGo(id); }, true});
		keep(all, std::move(one));
	}
	Sheet pens{"Animals", kept.news.empty() ? "Farmers bring different ones every week." : kept.news, {}};
	for (int32_t id : region.waitingHere())
	{
		const std::string name = kept.find(id)->name;
		if (pens.list.size() < 4 && region.careRefusal(id, Care::Feed).empty()) { pens.list.push_back({"Feed " + name + ", who is waiting for somebody", [r, id] { return r->careFor(id, Care::Feed); }}); }
		if (pens.list.size() < 4 && region.careRefusal(id, Care::Sit).empty()) { pens.list.push_back({"Sit with " + name + ", who is waiting for somebody", [r, id] { return r->careFor(id, Care::Sit); }}); }
	}
	for (const AnimalSale& s : region.animalsForSale())
	{
		const Kin kind = s.kind;
		pens.list.push_back({std::string("Buy a ") + kinName(kind) + ", for " + coins(static_cast<float>(s.price)), [r, kind] { return r->buyAnimal(kind); }});
	}
	keep(all, std::move(pens));
	Sheet hands{"The Five Hands", "Thieves, assassins, mercenaries, mages and merchants.", {}};
	if (!outside)
	{
		if (!guilds.notes.empty()) { hands.list.push_back({"What you last heard", [r] { return r->guilds().notes.empty() ? said("Nothing.") : said(r->guilds().notes.back().text); }}); }
		const int hour = static_cast<int>(region.now() % kDay) / 60;
		for (int h = 0; h < kHands; ++h)
		{
			const Hand hand = static_cast<Hand>(h);
			const std::vector<Id> who = region.handPeople(hand);
			if (who.empty()) { if (hiddenHand(hand) && hour >= 18 && hour <= 22) { hands.list.push_back({std::string("Ask in the tavern about ") + handName(hand), [r, hand] { return r->seekHand(hand); }}); } }
			else if (!guilds.rank[h]) { const Id first = who[0]; hands.list.push_back({"Ask " + town.fullName(first) + " to let you into " + handName(hand), [r, first] { return r->joinHand(first); }}); }
			else { hands.list.push_back({std::string("Leave ") + handName(hand), [r, hand] { return r->leaveHand(hand); }, true}); }
		}
	}
	keep(all, std::move(hands));
	Sheet feast{"What's on", "Festivals, other people's great days, and an evening in the tavern.", {}};
	if (region.festivalNow(here) && !outside)
	{
		for (int k = 0; k < kContests && feast.list.size() < 6; ++k)
		{
			const Contest c = static_cast<Contest>(k);
			if (region.contestRefusal(c).empty()) { feast.list.push_back({std::string("Enter ") + contestName(c), [r, c] { return r->compete(c); }}); }
		}
	}
	for (const Invite& v : region.invitations())
	{
		if (feast.list.size() >= 6 || v.start - region.now() > 300) { break; }
		if (v.kind == GatherKind::Festival || v.a < 0) { continue; }
		const int at = v.index;
		const std::string who = town.fullName(v.a);
		feast.list.push_back({(v.kind == GatherKind::Wedding ? "Go to the wedding of " : v.kind == GatherKind::Funeral ? "Go to the funeral of " : v.kind == GatherKind::Trial ? "Watch the trial of " : "Visit the new child, ") + who, [r, at] { return r->attend(at); }});
	}
	if (region.showRefusal(Contest::Story).empty()) { feast.list.push_back({"Tell a story in the tavern", [r] { return r->perform(Contest::Story); }}); }
	if (region.showRefusal(Contest::Music).empty()) { feast.list.push_back({"Play and sing in the tavern", [r] { return r->perform(Contest::Music); }}); }
	if (!outside) { feast.list.push_back({"Play dice for 5 coins", [r] { return r->dice(5, false); }}); }
	keep(all, std::move(feast));
	const Magic& magic = region.magic();
	Sheet arts{"Magic", "", {}};
	auto cast = [r](School g, int target) { return [r, g, target] { return r->cast(g, target); }; };
	if (!outside)
	{
		if (magic.known[static_cast<int>(School::Mend)] > 0 && (me.injury > 0.05f || me.illness > 0.05f)) { arts.list.push_back({"Mend yourself by magic", cast(School::Mend, me.id), false, static_cast<int>(School::Mend), static_cast<int>(School::Mend)}); }
		if (magic.known[static_cast<int>(School::Weather)] > 0) { arts.list.push_back({"Call the rain", cast(School::Weather, None), false, static_cast<int>(School::Weather), static_cast<int>(School::Weather)}); }
		if (magic.known[static_cast<int>(School::Fire)] > 0) { arts.list.push_back({"Quiet the fire", cast(School::Fire, None), false, static_cast<int>(School::Fire), static_cast<int>(School::Fire)}); }
		if (magic.known[static_cast<int>(School::Ward)] > 0) { arts.list.push_back({"Ward this building", cast(School::Ward, None), false, static_cast<int>(School::Ward), static_cast<int>(School::Ward)}); }
		if (magic.known[static_cast<int>(School::Grow)] > 0) { arts.list.push_back({"Make things grow here", cast(School::Grow, None), false, static_cast<int>(School::Grow), static_cast<int>(School::Grow)}); }
		if (magic.known[static_cast<int>(School::Glamour)] > 0) { arts.list.push_back({"Put on a glamour", cast(School::Glamour, None), false, static_cast<int>(School::Glamour), static_cast<int>(School::Glamour)}); }
		if (magic.known[static_cast<int>(School::Dead)] > 0) { for (const Haunting& h : magic.haunts) { if (h.known && h.town == here) { arts.list.push_back({"Speak with " + town.fullName(h.who) + ", who is dead", cast(School::Dead, h.id), false, static_cast<int>(School::Dead), static_cast<int>(School::Dead)}); break; } } }
		for (size_t i = 0; i < magic.spells.size(); ++i) { const int spell = static_cast<int>(i); arts.list.push_back({"Cast " + magic.spells[i].name, [r, spell] { return r->castSpell(spell, None); }, false, static_cast<int>(magic.spells[i].a), static_cast<int>(magic.spells[i].b)}); }
	}
	if (!arts.list.empty()) { arts.note = "The Mana today: " + std::string(manaName(magic.mana)) + "." + (magic.strain > 60 ? " You are worn thin, and should rest." : magic.strain > 25 ? " You feel the last one in your teeth." : ""); }
	keep(all, std::move(arts));
	if (!bench) { return all; }
	craftSheets(region, *bench, all);
	if (!outside && me.act.place >= 0)
	{
		const Place& at = town.places()[static_cast<size_t>(me.act.place)];
		if (at.kind == PlaceKind::School || at.kind == PlaceKind::Temple || at.kind == PlaceKind::Hall || town.playerHome() == at.id) { bookSheets(region, *bench, all); }
	}
	return all;
}
}
