#include "HorizonDoings.h"

#include <algorithm>
#include <cmath>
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
	keep(all, {"Ask what they think", "", {{"Will there be a war?", ask(Topic::Crown, None)}, {"Who do you pray to?", ask(Topic::Faith, None)}, {"Tell me about your people", ask(Topic::Peoples, None)}, {"Is there much crime here?", ask(Topic::Law, None)}, {"What do you like?", ask(Topic::Tastes, None)}}});

	Sheet kind{"Be kind", "", {}};
	kind.list = {{"Pay a compliment", deed(Deed::Compliment)}, {"Tell a joke", deed(Deed::Joke)}, {"Give 10 coins", deed(Deed::Gift, None, 10)}, {"Give 50 coins", deed(Deed::Gift, None, 50)}, {"Help with their work", deed(Deed::HelpWork)}, {"Ask for a job", deed(Deed::AskWork)}};
	if (adult) { kind.list.push_back({"Flirt", deed(Deed::Flirt)}); }
	kind.list.push_back({"Apologise", deed(Deed::Apologise)});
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

std::vector<Sheet> doingsHere(Region& region, int landmark)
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
