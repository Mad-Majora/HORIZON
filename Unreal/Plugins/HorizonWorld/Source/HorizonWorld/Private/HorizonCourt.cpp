#include "HorizonCourt.h"

#include <algorithm>
#include <cmath>

#include "HorizonClay.h"
#include "horizon/justice.h"
#include "horizon/town.h"

namespace hz::court
{
namespace
{
using namespace clay;
float f(int v) { return static_cast<float>(v); }
float away(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
float facing(V3 from, V3 to) { return std::atan2(to.y - from.y, to.x - from.x); }
V3 stand(const Room& r, float across, float down) { return r.middle + r.toBench * across + r.along * down; }
V3 dock(const Room& r, int of, int cases) { return stand(r, -(r.half + 0.95f), r.seat(of, cases)); }
}

Room room(const Place& hall, int cases)
{
	Room r;
	for (size_t i = 0; i < hall.rooms.size() && !r.good; ++i)
	{
		const hz::Room& q = hall.rooms[i];
		if (q.floor != 0) { continue; }
		const Furn* table = nullptr;
		for (const Furn& t : hall.furniture) { if (t.kind == FurnKind::Table && t.room == static_cast<int>(i)) { table = &t; } }
		const Door* street = nullptr;
		for (const Door& d : hall.doors) { if (d.b == None && d.a == static_cast<int>(i)) { street = &d; } }
		if (!table || !street) { continue; }
		r.good = true;
		r.x = q.x; r.y = q.y; r.w = q.w; r.h = q.h;
		const bool tall = table->h > table->w;
		r.middle = {table->x + table->w / 2, table->y + table->h / 2, 0};
		r.half = (tall ? table->w : table->h) / 2;
		r.reach = (tall ? table->h : table->w) / 2;
		r.door = {street->x, street->y, 0};
		r.along = tall ? V3{0, 1, 0} : V3{1, 0, 0};
		r.toBench = tall ? V3{r.door.x > r.middle.x ? -1.0f : 1.0f, 0, 0} : V3{0, r.door.y > r.middle.y ? -1.0f : 1.0f, 0};
		// Everywhere a person could stand and see, but for the table, the space round the accused, and the way in.
		Dice d(static_cast<uint32_t>(hall.id) * 13 + 5);
		for (int k = 0; k < 6000 && r.spots.size() < 130; ++k)
		{
			const V3 p{r.x + d(0.45f, r.w - 0.45f), r.y + d(0.45f, r.h - 0.45f), 0}, off = p - r.middle;
			const float across = dot(off, r.toBench), down = dot(off, r.along);
			if (std::abs(across) < r.half + 0.5f && std::abs(down) < r.reach + 0.5f) { continue; }
			if (away(p, r.door) < 1.2f) { continue; }
			bool clear = true;
			for (int c = 0; c < std::max(1, cases) && clear; ++c)
			{
				const V3 in = dock(r, c, cases), judge = stand(r, r.half + 0.7f, r.seat(c, cases));
				clear = away(p, in) > 1.7f && away(p, judge) > 1.6f && !(across < 0 && across > -(r.half + 1.9f) && std::abs(down - r.seat(c, cases)) < 3.4f);
			}
			for (const Furn& t : hall.furniture) { if (t.room == static_cast<int>(i) && p.x > t.x - 0.4f && p.x < t.x + t.w + 0.4f && p.y > t.y - 0.4f && p.y < t.y + t.h + 0.4f) { clear = false; } }
			const float apart = k < 2500 ? 0.8f : 0.62f;
			for (size_t s = 0; s < r.spots.size() && clear; ++s) { clear = away(p, r.spots[s]) > apart; }
			if (clear) { r.spots.push_back(p); }
		}
		const V3 best = dock(r, 0, 1);
		std::sort(r.spots.begin(), r.spots.end(), [&](const V3& a, const V3& b) { return away(a, best) < away(b, best); });
	}
	return r;
}

Part part(const Town& town, const Case& about, Id who)
{
	if (who == about.suspect) { return Part::Accused; }
	if (who == about.victim) { return Part::Victim; }
	if (who == town.mayor()) { return Part::Judge; }
	const Person& p = town.people()[static_cast<size_t>(who)];
	if (p.business >= 0 && town.businesses()[static_cast<size_t>(p.business)].kind == BizKind::Watch) { return Part::Guard; }
	for (const Statement& s : about.said) { if (s.who == who) { return Part::Witness; } }
	return Part::Watch;
}

Guest guest(const Room& r, Part part, int which, int of, int cases, float minutes, float verdict)
{
	const float here = r.seat(of, cases), side = which % 2 ? -1.0f : 1.0f;
	const V3 in = dock(r, of, cases), judge = stand(r, r.half + 0.65f, here);
	const bool open = minutes >= 0 && minutes < verdict, over = minutes >= verdict;
	// They are heard in turn, a few minutes each, and the judge between them.
	const int turn = open ? static_cast<int>(minutes / 3) : -1;
	Guest g;
	switch (part)
	{
	case Part::Judge: g = {judge, facing(judge, in), (open && turn % 2 == 0) || (over && minutes < verdict + 5) ? Way::Speak : Way::Sit}; break;
	case Part::Accused: g = {in, facing(in, judge), turn % 8 == 5 ? Way::Speak : over ? Way::Bow : Way::Hush}; break;
	case Part::Guard:
		if (which < 2) { g.at = stand(r, -(r.half + 1.2f), here + side * 0.95f); g.yaw = facing(g.at, judge); }
		else { g.at = r.door + r.toBench * 0.7f + r.along * (side * (1.35f + 0.8f * f(which / 2 - 1))); g.yaw = facing(g.at, in); }
		break;
	case Part::Victim: g.at = stand(r, -(r.half + 0.9f), here + 2.3f); g.yaw = facing(g.at, judge); g.way = turn % 8 == 1 ? Way::Speak : Way::Hush; break;
	case Part::Witness:
		g.at = stand(r, -(r.half + 0.8f + 0.75f * f(which / 2)), here - 2.1f - 0.8f * f(which % 2));
		g.yaw = facing(g.at, judge);
		g.way = turn % 8 == 3 + 4 * (which % 2) && (turn / 8) * 2 + which % 2 == which ? Way::Speak : Way::Hush;
		break;
	default:
		if (r.spots.empty()) { g.at = r.door; break; }
		g.at = r.spots[static_cast<size_t>(which) % r.spots.size()];
		g.yaw = facing(g.at, over && which % 3 ? r.door : in);
		g.way = over || minutes < 0 ? (which % 4 ? Way::Speak : Way::Hush) : Way::Hush;
		break;
	}
	return g;
}
}
