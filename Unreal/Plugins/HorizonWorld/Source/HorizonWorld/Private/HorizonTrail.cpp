#include "HorizonTrail.h"

#include <algorithm>
#include <cmath>

#include "HorizonClay.h"
#include "HorizonCountry.h"

namespace hz::trail
{
namespace
{
using namespace clay;
constexpr V3 Up{0, 0, 1}, Earth{0.05f, 0.034f, 0.021f};
constexpr float Ahead = 75.0f, Settled = 6.0f;
float f(int v) { return static_cast<float>(v); }
float apart(float ax, float ay, float bx, float by) { return std::hypot(ax - bx, ay - by); }
const char* wind(float dx, float dy)
{
	static const char* const names[] = {"east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east"};
	return names[static_cast<int>(std::lround(std::atan2(dy, dx) / (Tau / 8)) + 8) % 8];
}

void dent(Mesh& m, Dice& d, V3 at, float longer, float wider, float turn)
{
	constexpr int Round = 9;
	const V3 x = round(turn, 1), y = round(turn + Tau / 4, 1);
	const int32_t mid = put(m, at, Up, Earth * 0.7f);
	for (int k = 0; k < Round; ++k) { const float a = Tau * f(k) / Round, r = d(0.9f, 1.1f); put(m, at + x * (std::cos(a) * longer * r) + y * (std::sin(a) * wider * r), Up, Earth * d(0.9f, 1.5f)); }
	for (int k = 0; k < Round; ++k) { face(m, mid, mid + 1 + k, mid + 1 + (k + 1) % Round); }
}
void hoof(Mesh& m, Dice& d, V3 at, float size, float turn)
{
	const V3 y = round(turn + Tau / 4, size * 0.3f);
	dent(m, d, at + y, size * 0.55f, size * 0.22f, turn - 0.12f); dent(m, d, at - y, size * 0.55f, size * 0.22f, turn + 0.12f);
}
void paw(Mesh& m, Dice& d, V3 at, float size, float turn, int toes)
{
	dent(m, d, at, size * 0.34f, size * 0.42f, turn);
	for (int k = 0; k < toes; ++k) { const float a = turn + (f(k) - f(toes - 1) / 2) * (1.5f / f(toes)); dent(m, d, at + round(a, size * 0.62f), size * 0.17f, size * 0.12f, a); }
}
}

bool leaves(Beast kind) { return kind != Beast::Serpent && kind != Beast::Gryphon; }

void Trail::begin(const Country& country, int of, Beast what, Vec2 feet, Vec2 quarry)
{
	marks.clear();
	band = of;
	kind = what;
	best = 0;
	// Out to where the houses end. Whoever asks in town is told which side that is.
	const float far = std::max(1.0f, apart(feet.x, feet.y, quarry.x, quarry.y)), dx = (quarry.x - feet.x) / far, dy = (quarry.y - feet.y) / far;
	float out = 3;
	while (out < far && country.toSettlement(feet.x + dx * out, feet.y + dy * out) < Settled + 6) { out += 2; }
	marks.push_back({feet.x + dx * out, feet.y + dy * out, std::atan2(dy, dx), false});
	marks.back().wet = country.toWater(marks.back().x, marks.back().y) < 0.3f;
	follow(country, feet, quarry);
}

void Trail::follow(const Country& country, Vec2 feet, Vec2 quarry)
{
	if (marks.empty()) { return; }
	float away = 0;
	const int here = nearest(feet, away);
	if (away < 12) { best = std::max(best, here); }
	// Somebody who has lost it must not find it laid out to the horizon when they come back, nor make it grow by standing still.
	for (int k = 0; k < 400; ++k)
	{
		const Mark& last = marks.back();
		if (static_cast<float>(static_cast<int>(marks.size()) - best) * Step > Ahead || apart(last.x, last.y, quarry.x, quarry.y) < Close) { break; }
		const float n = f(static_cast<int>(marks.size())) + f(band % 97), straight = std::atan2(quarry.y - last.y, quarry.x - last.x);
		const float wander = (0.5f * std::sin(n * 0.11f) + 0.35f * std::sin(n * 0.047f + 2)) * std::min(1.0f, apart(last.x, last.y, quarry.x, quarry.y) / 60);
		Mark next;
		for (int turn = 0; turn < 12; ++turn)
		{
			// Round the houses, not through them. Animals swim, but not for the pleasure of it.
			const float way = straight + wander + f((turn + 1) / 2) * (turn % 2 ? 0.45f : -0.45f);
			next = {last.x + std::cos(way) * Step, last.y + std::sin(way) * Step, way, false};
			if (country.toSettlement(next.x, next.y) >= std::min(Settled, country.toSettlement(last.x, last.y) + 0.2f)) { break; }
		}
		next.wet = country.toWater(next.x, next.y) < 0.3f;
		marks.push_back(next);
	}
}

int Trail::nearest(Vec2 feet, float& away) const
{
	int at = 0;
	away = 1e9f;
	for (size_t i = 0; i < marks.size(); ++i) { const float d = apart(marks[i].x, marks[i].y, feet.x, feet.y); if (d < away) { away = d; at = static_cast<int>(i); } }
	return at;
}

std::string Trail::read(Vec2 feet, Vec2 quarry, int count) const
{
	if (marks.empty()) { return ""; }
	const std::string what = beastGroup(kind, count), name = what.empty() ? what : std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(what[0])))) + what.substr(1);
	if (apart(feet.x, feet.y, quarry.x, quarry.y) < 70) { return name + ": close by. Go quietly."; }
	float away = 0;
	const int here = nearest(feet, away);
	if (away > 14)
	{
		const Mark& m = marks[static_cast<size_t>(best > 0 ? here : 0)];
		const int paces = std::max(1, static_cast<int>(std::lround(apart(feet.x, feet.y, m.x, m.y) / 10))) * 10;
		return name + (best > 0 ? ": you have lost the trail. It is " : ": the trail begins ") + std::to_string(paces) + " paces to the " + wind(m.x - feet.x, m.y - feet.y) + ".";
	}
	const Mark& on = marks[std::min(marks.size() - 1, static_cast<size_t>(here) + 12)];
	const Mark& from = marks[static_cast<size_t>(here)];
	if (from.wet) { return name + ": into the water here, and on to the " + wind(on.x - from.x, on.y - from.y) + "."; }
	return name + ": tracks, going " + wind(on.x - from.x, on.y - from.y) + ".";
}

figure::Mesh print(Beast kind)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(kind) * 41u + 9u);
	constexpr float Lies = 0.02f;
	// Grass lies the way they went, which shows from further off than any print.
	const bool big = kind == Beast::Troll || kind == Beast::Wyrm || kind == Beast::Aurochs || kind == Beast::Bear, cold = kind == Beast::Wight;
	const float wide = kind == Beast::Wyrm ? 1.1f : big ? 0.55f : 0.42f;
	for (int k = 0; k < (big ? 34 : 24); ++k)
	{
		const V3 at{d(-0.85f, 0.6f), d(-wide, wide), Lies + 0.012f * d()};
		const V3 tint = cold ? V3{0.5f, 0.55f, 0.6f} : mix(V3{0.3f, 0.27f, 0.1f}, V3{0.16f, 0.2f, 0.06f}, d());
		leaf(m, at, round(d(-0.35f, 0.35f), 1, 0.03f), Up, d(0.22f, 0.4f), 0.035f, tint);
	}
	const int through = kind == Beast::Wolf || kind == Beast::Deer || kind == Beast::Goat || cold ? 2 : 1;
	for (int one = 0; one < through; ++one)
	{
		const float lane = through > 1 ? (one ? 0.24f : -0.2f) : 0;
		for (int k = 0; k < (big ? 2 : 4); ++k)
		{
			const float along = big ? -0.42f + 0.85f * f(k) : -0.65f + 0.42f * f(k) + 0.1f * f(one), side = (k % 2 ? 1.0f : -1.0f), turn = d(-0.12f, 0.12f);
			const V3 at{along, lane + side * (big ? 0.22f : 0.07f), Lies + 0.016f};
			switch (kind)
			{
			case Beast::Hare: paw(m, d, at, 0.07f, turn, 3); break;
			case Beast::Wolf: paw(m, d, at, 0.13f, turn, 4); break;
			case Beast::Bear: paw(m, d, at, 0.27f, turn, 5); break;
			case Beast::Deer: case Beast::Goat: hoof(m, d, at, 0.1f, turn); break;
			case Beast::Boar: hoof(m, d, at, 0.1f, turn); dent(m, d, at - V3{0.08f, 0.03f, 0}, 0.018f, 0.014f, turn); dent(m, d, at - V3{0.08f, -0.03f, 0}, 0.018f, 0.014f, turn); break;
			case Beast::Aurochs: hoof(m, d, at, 0.2f, turn); break;
			case Beast::Troll: dent(m, d, at, 0.3f, 0.16f, turn); for (int t = 0; t < 4; ++t) { dent(m, d, at + V3{0.36f, -0.12f + 0.08f * f(t), 0}, 0.06f, 0.036f, turn); } break;
			case Beast::Wyrm: paw(m, d, at + V3{0, side * 0.6f, 0}, 0.45f, turn + side * 0.3f, 3); dent(m, d, {along, 0, Lies + 0.014f}, 0.5f, 0.28f, 0); break;
			default: dent(m, d, at, 0.15f, 0.055f, turn); break;  // the dead are barefoot
			}
		}
	}
	return m;
}
}  // namespace hz::trail
