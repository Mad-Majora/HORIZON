#include "HorizonDoings.h"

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
	keep(all, {"Ask what they think", "", {{"Will there be a war?", ask(Topic::Crown, None)}, {"Who do you pray to?", ask(Topic::Faith, None)}, {"Tell me about your people", ask(Topic::Peoples, None)}, {"Is there much crime here?", ask(Topic::Law, None)}, {"How do you do things here?", ask(Topic::Customs, None)}, {"What do you like?", ask(Topic::Tastes, None)}}});

	Sheet kind{"Be kind", "", {}};
	kind.list = {{"Pay a compliment", deed(Deed::Compliment)}, {"Tell a joke", deed(Deed::Joke)}, {"Give 10 coins", deed(Deed::Gift, None, 10)}, {"Give 50 coins", deed(Deed::Gift, None, 50)}, {"Help with their work", deed(Deed::HelpWork)}, {"Ask for a job", deed(Deed::AskWork)}};
	if (adult) { kind.list.push_back({"Flirt", deed(Deed::Flirt)}); }
	kind.list.push_back({"Apologise", deed(Deed::Apologise)});
	if (adult) { kind.list.push_back({"Ask them to be sworn kin", [r, who] { return r->swearKin(who); }}); }
	keep(all, std::move(kind));

	Sheet cruel{"Be cruel", "People who see it will remember.", {}};
	cruel.list = {{"Insult", deed(Deed::Insult), true}, {"Threaten", deed(Deed::Threaten), true}, {"Start a fight", deed(Deed::Fight), true}};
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
		close.list.push_back({label, [r, who, g] { return r->cast(g, who); }, g == School::Curse});
	}
	keep(all, std::move(close));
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

std::vector<Sheet> doingsHere(Region& region, int landmark, Id plot)
{
	std::vector<Sheet> all;
	Region* r = &region;
	const int here = region.playerTown();
	if (here < 0 || region.depths().inside >= 0) { return all; }
	Town& town = region.at(here);
	const Person& me = person(town, town.player());
	const bool outside = region.playerOutside();

	if (landmark >= 0 && landmark < static_cast<int>(region.landmarks().size()))
	{
		Sheet sight{region.landmarks()[static_cast<size_t>(landmark)].name, "", {{"Look at it", [r, landmark] { return said(r->landmarkText(landmark)); }}}};
		if (!region.landmarkPast(landmark).empty()) { sight.list.push_back({"Remember what is said of it", [r, landmark] { return said(r->landmarkPast(landmark)); }}); }
		keep(all, std::move(sight));
	}

	if (!outside && plot >= 0 && plot < static_cast<Id>(town.places().size()) && !town.places()[static_cast<size_t>(plot)].built) { plotSheets(region, plot, all); }
	else if (!outside && me.act.place >= 0) { roomSheet(region, me.act.place, all); }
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
		if (at.kind == PlaceKind::Temple) { spot.list.push_back({"Ask for a blessing", [r] { return r->askBlessing(); }}); }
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
	if (region.life().dying) { self.note += " You are dying, and you know it."; }
	if (region.life().dying || town.age(me) >= 45)
	{
		int offered = 0;
		for (const Heir& h : region.heirs())
		{
			if (h.soul == region.life().chosen || ++offered > 3) { continue; }
			const int32_t soul = h.soul;
			self.list.push_back({"Leave everything to " + region.town(h.town).people()[static_cast<size_t>(h.who)].given + ", " + h.how, [r, soul] { return r->nameHeir(soul); }});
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
		feast.list.push_back({(v.kind == GatherKind::Wedding ? "Go to the wedding of " : v.kind == GatherKind::Funeral ? "Go to the funeral of " : "Visit the new child, ") + who, [r, at] { return r->attend(at); }});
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
		if (magic.known[static_cast<int>(School::Mend)] > 0 && (me.injury > 0.05f || me.illness > 0.05f)) { arts.list.push_back({"Mend yourself by magic", cast(School::Mend, me.id)}); }
		if (magic.known[static_cast<int>(School::Weather)] > 0) { arts.list.push_back({"Call the rain", cast(School::Weather, None)}); }
		if (magic.known[static_cast<int>(School::Fire)] > 0) { arts.list.push_back({"Quiet the fire", cast(School::Fire, None)}); }
		if (magic.known[static_cast<int>(School::Ward)] > 0) { arts.list.push_back({"Ward this building", cast(School::Ward, None)}); }
		if (magic.known[static_cast<int>(School::Grow)] > 0) { arts.list.push_back({"Make things grow here", cast(School::Grow, None)}); }
		if (magic.known[static_cast<int>(School::Glamour)] > 0) { arts.list.push_back({"Put on a glamour", cast(School::Glamour, None)}); }
		if (magic.known[static_cast<int>(School::Dead)] > 0) { for (const Haunting& h : magic.haunts) { if (h.known && h.town == here) { arts.list.push_back({"Speak with " + town.fullName(h.who) + ", who is dead", cast(School::Dead, h.id)}); break; } } }
	}
	keep(all, std::move(arts));
	return all;
}
}
