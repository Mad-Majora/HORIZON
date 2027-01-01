#include "HorizonThreads.h"

#include "HorizonClay.h"

#include <algorithm>
#include <cmath>

namespace hz::threads
{
namespace
{
using namespace clay;
constexpr int Threads = 34, Steps = 26;
enum Kind { Mend, Sight, Weather, Dead, Curse, Fire, Enchant, Ward, Grow, Glamour };
constexpr V3 Up{0, 0, 1};

float ease(float from, float to, float v) { const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
V3 aside(V3 way) { return {-way.y, way.x, 0}; }

/** One thread's own luck. */
struct Luck { float turn, reach, high, late, spin, wave, one, two; };

/** From the air to the hands, and into a knot that turns there. */
V3 gather(const Cast& c, const Luck& k, float u)
{
	const float left = std::max(0.0f, 1 - u), far = k.reach * std::pow(left, 1.25f), turn = k.turn + k.spin * (left * 1.7f + std::max(0.0f, u - 1) * 5);
	const V3 side = aside(c.ahead), knot = side * (std::cos(turn) * 0.11f) + Up * (std::sin(turn) * 0.11f) + c.ahead * (0.05f * std::sin(turn * 2 + k.one * Tau));
	const V3 out = c.ahead * (0.35f + 0.9f * k.two) + side * std::cos(turn) + Up * (std::sin(turn) * 0.75f + 0.15f);
	return c.hands + knot + out * far + Up * (0.16f * far * std::sin(u * 7 + k.wave));
}

/** What the threads become. 0 is the hands and 1 the end. */
V3 land(const Cast& c, int school, const Luck& k, float u, float seconds)
{
	const V3 side = aside(c.ahead);
	const float turn = k.turn + k.spin * u * 2.2f;
	auto fly = [&](V3 to, float part) { const float t = ease(0, part, u); return mix(c.hands, to, t) + Up * (0.45f * k.high * 4 * t * (1 - t) * 0.5f) + side * ((k.one - 0.5f) * 1.1f * 4 * t * (1 - t) * 0.5f); };
	switch (school)
	{
	case Mend:
	{
		// Round whoever it is for, rising from the ground like dust in a sunbeam.
		const float t = std::max(0.0f, u - 0.35f) / 0.65f;
		return mix(fly(c.aim + Up * -0.85f + round(turn, 0.55f), 0.38f), c.aim + Up * (-0.85f + 2.1f * t * (0.6f + 0.5f * k.high)) + round(turn + t * 4, 0.55f - 0.2f * t), ease(0.3f, 0.45f, u));
	}
	case Curse:
	{
		// Straight at them, then closing like a net.
		const float t = std::max(0.0f, u - 0.35f) / 0.65f;
		return mix(fly(c.aim + round(turn, 0.7f, (k.high - 0.5f) * 1.5f), 0.38f), c.aim + V3{std::cos(turn) * std::cos(k.wave), std::sin(turn) * std::cos(k.wave), std::sin(k.wave)} * (0.75f * (1 - t) + 0.12f) + Up * (0.3f * (k.high - 0.5f)), ease(0.3f, 0.5f, u));
	}
	case Sight:
	{
		// Rings that open outwards from the eyes, as when a stone falls into water.
		const float ring = 0.3f + 5.5f * u * (0.55f + 0.45f * std::floor(k.one * 3) / 2);
		return mix(c.hands, c.hands + Up * (0.05f * std::sin(turn * 5)) + round(k.turn + u * 1.4f, ring), ease(0, 0.2f, u));
	}
	case Weather:
		return c.hands + round(turn * 1.3f + u * 5, 0.1f + 5.5f * u * u * (0.4f + 0.6f * k.one)) + Up * (19 * u * u * (0.6f + 0.4f * k.high)) + c.ahead * (3 * u);
	case Dead:
	{
		// Down into the ground ahead, and up again somewhere near, thin and trembling.
		const V3 grave = c.self + c.ahead * 2.2f, spot = grave + round(k.turn, 0.9f * k.one);
		if (u < 0.45f) { return mix(c.hands, spot, ease(0, 0.45f, u)) + Up * (0.5f * std::sin(u / 0.45f * Tau / 2)); }
		const float t = (u - 0.45f) / 0.55f;
		return spot + Up * (1.9f * t) + round(turn * 3 + t * 9, 0.14f * t + 0.04f) + round(seconds * 23 + k.wave, 0.03f);
	}
	case Fire:
	{
		const float t = std::max(0.0f, u - 0.2f) / 0.8f;
		return c.hands + c.ahead * (0.9f * ease(0, 0.4f, u)) + round(turn * 2 + t * 7, (0.1f + 0.3f * std::sin(t * 3.1f)) * ease(0, 0.3f, u)) + Up * (1.5f * t * t * (0.5f + 0.5f * k.high));
	}
	case Ward:
	{
		// Out along the ground to a ring, and up into a dome overhead.
		constexpr float Far = 3.6f;
		const float t = std::max(0.0f, u - 0.3f) / 0.7f, lift = t * Tau / 4 * 0.97f;
		if (k.one < 0.3f) { return mix(c.hands, c.self + Up * (0.08f + 1.1f * std::floor(k.two * 3)) + round(k.turn + t * 3.2f, Far * std::cos(std::asin((0.08f + 1.1f * std::floor(k.two * 3)) / Far))), ease(0, 0.3f, u)); }
		return mix(c.hands, c.self + round(k.turn, Far * std::cos(lift), 0.05f + Far * std::sin(lift)), ease(0, 0.3f, u));
	}
	case Grow:
	{
		// Into the ground, and out through it like roots. Here and there something curls up.
		const V3 root = c.self + c.ahead * 1.2f;
		const float t = std::max(0.0f, u - 0.28f) / 0.72f, curl = k.one < 0.45f ? ease(0.6f, 1, t) : 0;
		return mix(c.hands + Up * (0.3f * std::sin(u * 11) * (1 - ease(0, 0.28f, u))), root + round(k.turn + 0.45f * std::sin(t * 7 + k.wave), 4.2f * t * (0.45f + 0.55f * k.two), 0.06f + 0.75f * curl * (0.4f + k.high)) + round(curl * 7, 0.16f * curl), ease(0, 0.28f, u));
	}
	default:
	{
		// A glamour or a charm wraps its maker, or the thing in their hands.
		const float wide = school == Enchant ? 0.16f + 0.16f * std::sin(u * 3.1f) : 0.75f, tall = school == Enchant ? 0.5f : 1.9f;
		const V3 middle = school == Enchant ? c.hands + c.ahead * 0.15f : c.self + c.ahead * 0.35f;
		return mix(c.hands, middle + round(turn * 1.5f + u * 6, wide) + Up * (school == Enchant ? tall * (u - 0.5f) * (k.high - 0.3f) * 2 : 0.1f + tall * u), ease(0, 0.25f, u));
	}
	}
}
}

bool isDark(int school) { return school == Dead || school == Curse || school == Glamour; }

V3 colour(int school)
{
	switch (school)
	{
	case Mend: case Ward: return {1.0f, 0.78f, 0.36f};
	case Grow: return {0.86f, 0.9f, 0.34f};
	case Dead: case Curse: case Glamour: return {0.42f, 0.1f, 0.95f};
	case Fire: return {1.0f, 0.3f, 0.05f};
	case Weather: return {0.42f, 0.6f, 0.78f};
	case Enchant: return {0.3f, 0.85f, 0.72f};
	default: return {0.72f, 0.76f, 0.82f};
	}
}

float shine(float seconds)
{
	return ease(0.15f, Gather, seconds) * (1 - ease(Whole - 1.3f, Whole, seconds)) * (1 + 0.8f * std::exp(-std::pow((seconds - Gather) / 0.2f, 2.0f)));
}

V3 heart(const Cast& c, float seconds)
{
	const V3 end = c.a == Weather ? c.hands + Up * 4 : c.a == Ward || c.a == Glamour ? c.self + Up * 1.2f : c.a == Dead || c.a == Grow ? c.self + c.ahead * 1.8f + Up * 0.5f : c.a == Mend || c.a == Curse ? c.aim : c.hands + c.ahead * 0.5f;
	return mix(c.hands, end, ease(Gather, Gather + 0.7f, seconds));
}

Ribbons weave(const Cast& c, float seconds, V3 eye)
{
	Ribbons r;
	if (seconds < 0 || seconds > Whole) { return r; }
	Dice dice(c.seed * 31 + static_cast<uint32_t>(c.a) * 7 + 5);
	for (int i = 0; i < Threads; ++i)
	{
		const Luck k{dice(0, Tau), dice(0.7f, 2.1f), dice(), dice(), dice() < 0.5f ? dice(-1.4f, -0.7f) : dice(0.7f, 1.4f), dice(0, Tau), dice(), dice()};
		const int school = i % 2 ? c.b : c.a;
		const bool dark = isDark(school), light = school == Mend || school == Ward || school == Grow;
		float now = seconds;
		if (dark)
		{
			// Still, then somewhere else.
			const float beat = now * 7 + k.late, whole = std::floor(beat);
			now = (whole + ease(0.72f, 1, beat - whole) - k.late) / 7;
		}
		const float start = k.late * (light ? 0.75f : 0.5f), drawn = std::max(0.0f, now - start) / (Gather - start * 0.8f), gone = c.fails ? 0.0f : std::max(0.0f, now - Gather - 0.25f * k.late) / (light ? 2.3f : dark ? 1.5f : 1.8f);
		const float head = gone > 0 ? std::min(1.0f, gone) : std::min(1.0f + (drawn - 1) * 0.6f, 1.5f), length = gone > 0 ? 0.5f : 0.42f;
		if (gone <= 0 && drawn <= 0) { continue; }
		const float end = gone > 0 ? (1 - ease(Whole - 1.3f, Whole - 0.05f, seconds)) : ease(0, 0.25f, drawn) * (c.fails ? 1 - ease(Gather, Gather + 0.7f, seconds + 0.4f * k.one) : 1.0f), wide = (0.006f + 0.008f * k.two) * (dark ? 1.7f : 1.0f) * (gone > 0 && school == Weather ? 1 + 8 * head : 1);
		const V3 tint = colour(school) * (0.75f + 0.5f * k.high);
		const int32_t first = static_cast<int32_t>(r.at.size());
		V3 path[Steps + 1];
		for (int s = 0; s <= Steps; ++s)
		{
			const float u = std::max(0.0f, head - length * (1 - static_cast<float>(s) / Steps));
			V3 p = gone > 0 ? land(c, school, k, u, seconds) : gather(c, k, u);
			if (dark) { const float shake = std::floor(now * 14 + k.wave); p = p + V3{std::sin(shake * 12.9f + static_cast<float>(s) * 2.1f), std::sin(shake * 7.3f + static_cast<float>(s) * 2.7f), std::sin(shake * 4.1f + static_cast<float>(s) * 1.9f)} * 0.018f; }
			path[s] = p;
		}
		for (int s = 0; s <= Steps; ++s)
		{
			const V3 along = path[std::min(s + 1, Steps)] - path[std::max(s - 1, 0)], look = path[s] - eye;
			const V3 side = unit(cross(unit(along), unit(look)));
			// Thin where it came from, and never thinner to the eye than a hair.
			const float t = static_cast<float>(s) / Steps, body = std::sin(std::min(1.0f, t * 1.08f) * Tau / 2 * 0.96f + 0.06f), half = std::max(wide * (0.35f + 0.65f * body), 0.0011f * std::sqrt(dot(look, look)));
			for (int e = 0; e < 2; ++e)
			{
				r.at.push_back(path[s] + side * (e ? half : -half));
				r.colour.push_back(tint); r.fade.push_back(std::max(0.0f, body) * end); r.across.push_back(static_cast<float>(e)); r.dark.push_back(dark ? 1.0f : 0.0f);
			}
			if (s < Steps) { const int32_t at = first + s * 2; r.faces.insert(r.faces.end(), {at, at + 1, at + 2, at + 1, at + 3, at + 2}); }
		}
	}
	return r;
}
}
