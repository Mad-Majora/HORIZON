#include "HorizonReact.h"

#include <algorithm>
#include <cmath>

namespace hz::react
{
namespace
{
constexpr float Tau = 6.2831853f;
float unit(float v) { return std::clamp(v, 0.0f, 1.0f); }
float apart(V3 a, V3 b) { const V3 d = a - b; return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); }
bool burns(Fill f) { return f == Fill::Oil || f == Fill::Spirits; }

/** The heat that gets from one place to another: most of it goes up, and with the wind. */
float reaches(V3 from, V3 to, float reach, const Air& air)
{
	const V3 d = to - from;
	const float up = d.z > 0 ? d.z * 0.55f : d.z * 1.4f, along = std::sqrt(d.x * d.x + d.y * d.y), wind = std::sqrt(air.windX * air.windX + air.windY * air.windY);
	const float carried = along > 0.05f && wind > 0.1f ? (d.x * air.windX + d.y * air.windY) / (along * wind) * std::min(1.0f, wind / 9) : 0;
	const float far = std::sqrt(up * up + along * along) / (reach * (1 + 0.45f * carried));
	return far >= 1 ? 0 : (1 - far) * (1 - far);
}
}  // namespace

void Scene::step(float dt, const Air& air)
{
	// Everything that gives off heat now.
	std::vector<Flame> hot = flames;
	for (const Body& b : bodies) { if (b.burning) { hot.push_back({b.at, 0.9f + b.size * 1.6f, 0.9f + 0.5f * b.oil}); } }
	for (const Pool& p : pools) { if (p.burning) { hot.push_back({p.at, 0.8f + p.size * 0.9f, p.what == Fill::Oil ? 1.5f : 1.9f}); } }

	for (Body& b : bodies)
	{
		const float damp = b.roofed ? 0 : air.rain;
		float gets = 0;
		for (const Flame& f : hot) { if (b.moved || !f.hearth) { gets += f.strong * reaches(f.at, b.at, f.reach + b.size * 0.5f, air); } }
		const bool feeds = b.stuff == Stuff::Wood || b.stuff == Stuff::Straw;
		b.wet = unit(b.wet + damp * dt * 0.08f - dt * (0.004f + (b.burning ? 0.05f : 0.25f * std::min(gets, 1.5f))));
		const float quick = b.stuff == Stuff::Straw ? 2.6f : 0.9f / std::pow(std::max(0.4f, b.mass), 0.42f);
		if (!b.burning) { b.heat = std::clamp(b.heat + dt * (b.wet > 0.05f ? 0.0f : gets * quick) - dt * 0.07f * b.heat, 0.0f, 2.0f); }
		if (!feeds) { continue; }
		const float catches = (b.stuff == Stuff::Straw ? 0.45f : 1.0f) * (1 - 0.6f * b.oil);
		if (!b.burning && b.heat >= catches && b.wet < 0.15f && b.fuel > 0) { b.burning = true; b.heat = 1.2f; events.push_back({Event::Caught, b.id, b.at}); }
		if (b.burning)
		{
			b.fuel -= dt / (b.lasts * (b.stuff == Stuff::Straw ? 7.0f : 13.0f) * std::pow(std::max(0.5f, b.mass), 0.55f));
			b.oil = std::max(0.0f, b.oil - dt * 0.08f / b.lasts);
			if (b.wet > 0.5f) { b.burning = false; b.heat = 0.1f; events.push_back({Event::Out, b.id, b.at}); }
			else if (b.fuel <= 0) { b.burning = false; b.fuel = 0; events.push_back({Event::Gone, b.id, b.at}); }
		}
		// Standing in something.
		for (const Pool& p : pools)
		{
			if (std::fabs(p.at.z - b.at.z) > 0.6f || std::hypot(p.at.x - b.at.x, p.at.y - b.at.y) > p.size / 2 + b.size * 0.3f) { continue; }
			if (p.what == Fill::Water) { b.wet = p.ice ? b.wet : unit(b.wet + dt * 0.3f * p.left); }
			else if (!b.burning) { b.oil = unit(b.oil + dt * 0.12f); }
		}
	}

	for (Pool& p : pools)
	{
		p.size += (p.full - p.size) * std::min(1.0f, dt * 3.5f);
		if (!burns(p.what))
		{
			float near = 0;
			for (const Flame& f : hot) { near += f.strong * reaches(f.at, p.at, f.reach, air); }
			p.ice = air.warmth < -1 && near < 0.1f;
			p.left -= p.ice ? 0 : dt * (0.006f + 0.1f * near - (p.roofed ? 0 : air.rain * 0.006f));
			continue;
		}
		if (!p.burning)
		{
			for (const Flame& f : hot) { p.heat += dt * f.strong * 2.2f * reaches(f.at, p.at, f.reach + p.size / 2, air); }
			p.heat = std::max(0.0f, p.heat - dt * 0.05f);
			p.left -= dt * (p.what == Fill::Spirits ? 0.02f : 0.002f);
			if (p.heat > (p.what == Fill::Spirits ? 0.2f : 0.45f)) { p.burning = true; events.push_back({Event::Caught, -1, p.at}); }
		}
		else { p.left -= dt / (p.what == Fill::Spirits ? 9.0f : 24.0f) * (1 + (p.roofed ? 0 : air.rain)); }
	}
	pools.erase(std::remove_if(pools.begin(), pools.end(), [](const Pool& p) { return p.left <= 0; }), pools.end());
}

void Scene::spill(V3 at, Fill what, float litres, bool roofed, bool alight)
{
	if (what == Fill::None || litres <= 0) { return; }
	const float full = 0.75f * std::sqrt(litres);
	if (what == Fill::Water)
	{
		bool steam = false;
		for (Body& b : bodies)
		{
			const float far = apart(b.at, at) / (0.6f + full);
			if (far >= 1) { continue; }
			steam = steam || b.burning || b.heat > 0.6f;
			b.wet = unit(b.wet + (1 - far) * litres * 0.45f);
			b.heat *= 0.3f;
			b.oil *= 0.8f;
		}
		for (Pool& p : pools)
		{
			if (!p.burning || apart(p.at, at) > p.size / 2 + full) { continue; }
			steam = true;
			// Water sinks under burning oil and throws it about. Spirits mix with it and go out.
			if (p.what == Fill::Oil) { p.full *= 1.45f; p.left = std::min(p.left, 0.75f); }
			else { p.burning = false; p.heat = 0; p.left = std::min(p.left, 0.3f); }
		}
		if (steam) { events.push_back({Event::Hiss, -1, at}); }
	}
	// It runs into what is there already.
	for (Pool& p : pools)
	{
		if (p.what != what || p.burning != alight || apart(p.at, at) > p.size * 0.5f) { continue; }
		p.full = std::min(4.5f, std::sqrt(p.full * p.full * p.left + full * full));
		p.left = 1;
		return;
	}
	Pool p;
	p.at = at; p.full = std::min(full, 4.5f); p.size = p.full * 0.25f; p.what = what; p.roofed = roofed; p.burning = alight && burns(what); p.heat = p.burning ? 1.0f : 0.0f;
	if (p.burning) { events.push_back({Event::Caught, -1, at}); }
	if (pools.size() > 40) { pools.erase(pools.begin()); }
	pools.push_back(p);
}

void Scene::scorch(V3 at, float reach, float heat)
{
	for (Body& b : bodies)
	{
		const float k = 1 - apart(b.at, at) / reach;
		if (k <= 0) { continue; }
		const float dried = std::min(b.wet, heat * k * 0.7f);
		b.wet -= dried;
		b.heat = std::min(2.0f, b.heat + std::max(0.0f, heat * k - dried));
	}
	for (Pool& p : pools) { if (const float k = 1 - apart(p.at, at) / (reach + p.size / 2); k > 0) { if (burns(p.what)) { p.heat += heat * k; } else { p.left -= heat * k * 0.4f; } } }
}

float Scene::blaze(V3 at, float reach) const
{
	float sum = 0;
	for (const Body& b : bodies) { if (b.burning) { sum += std::max(0.0f, 1 - apart(b.at, at) / reach) * (0.5f + b.size); } }
	for (const Pool& p : pools) { if (p.burning) { sum += std::max(0.0f, 1 - apart(p.at, at) / (reach + p.size / 2)) * (0.6f + p.size * 0.5f); } }
	return sum;
}

const WareInfo& ware(Ware which)
{
	static const WareInfo all[] = {
		{"crate", Stuff::Wood, Fill::None, 0, 12, 0.28f, 0.55f, false},
		{"barrel", Stuff::Wood, Fill::None, 0, 25, 0.35f, 0.8f, false},
		{"bale of straw", Stuff::Straw, Fill::None, 0, 9, 0.4f, 0.5f, false},
		{"jar of lamp oil", Stuff::Clay, Fill::Oil, 4, 5, 0.12f, 0.34f, true},
		{"jug of water", Stuff::Clay, Fill::Water, 3, 4, 0.11f, 0.3f, true},
		{"pail", Stuff::Wood, Fill::None, 9, 3, 0.16f, 0.3f, false},
		{"lamp", Stuff::Glass, Fill::Oil, 0.7f, 1.5f, 0.08f, 0.26f, true},
		{"bottle of spirits", Stuff::Glass, Fill::Spirits, 1, 1.2f, 0.05f, 0.29f, true},
		{"torch", Stuff::Wood, Fill::None, 0, 1, 0.05f, 0.6f, false},
	};
	return all[std::min(static_cast<int>(which), static_cast<int>(Ware::Count) - 1)];
}

figure::Mesh wareShape(Ware which)
{
	using L = std::vector<figure::Lump>;
	const V3 clay{0.34f, 0.16f, 0.085f}, dark{0.16f, 0.08f, 0.05f}, wood{0.25f, 0.14f, 0.065f}, iron{0.05f, 0.05f, 0.055f}, glass{0.05f, 0.14f, 0.07f}, glow{1.0f, 0.62f, 0.2f}, rope{0.4f, 0.3f, 0.16f};
	switch (which)
	{
	case Ware::OilJar: return figure::sculpt(L{{{0, 0, 7}, {0, 0, 17}, 8, 12, 1, 1, dark}, {{0, 0, 17}, {0, 0, 26}, 12, 5, 1, 1, dark}, {{0, 0, 27}, {0, 0, 30}, 5.5f, 5.5f, 1, 1, clay}, {{0, 0, 30}, {0, 0, 34}, 3, 3.4f, 1, 1, rope}}, 1.7f, 2);
	case Ware::Jug:
	{
		L b{{{0, 0, 6}, {0, 0, 15}, 7.5f, 10, 1, 1, clay}, {{0, 0, 15}, {0, 0, 26}, 9, 5, 1, 1, clay}, {{2, 0, 28}, {6, 0, 30}, 4.5f, 2, 1, 1, clay}};
		for (int i = 0; i < 5; ++i) { const float a = -1.3f + 0.6f * static_cast<float>(i), c = a + 0.6f; b.push_back({{-8 - 5 * std::cos(a), 0, 19 + 7 * std::sin(a)}, {-8 - 5 * std::cos(c), 0, 19 + 7 * std::sin(c)}, 1.3f, 1.3f, 1, 1, clay}); }
		return figure::sculpt(b, 1.6f, 1.5f);
	}
	case Ware::Pail:
	{
		L b{{{0, 0, 3}, {0, 0, 24}, 13, 15, 1, 1, wood}};
		b.push_back({{0, 0, 9}, {0, 0, 40}, 11, 14, 1, 1, wood, true});
		for (int i = 0; i < 12; ++i) { const float a = Tau * static_cast<float>(i) / 12, c = a + Tau / 12; b.push_back({{15 * std::cos(a), 15 * std::sin(a), 21}, {15 * std::cos(c), 15 * std::sin(c), 21}, 0.9f, 0.9f, 1, 1, iron}); }
		for (int i = 0; i < 8; ++i) { const float a = Tau / 2 * static_cast<float>(i) / 8, c = a + Tau / 16; b.push_back({{0, 14.5f * std::cos(a), 26 + 13 * std::sin(a)}, {0, 14.5f * std::cos(c), 26 + 13 * std::sin(c)}, 0.8f, 0.8f, 1, 1, rope}); }
		return figure::sculpt(b, 1.5f, 0.8f);
	}
	case Ware::Lamp: return figure::sculpt(L{{{0, 0, 1.5f}, {0, 0, 3}, 7, 7, 1, 1, iron}, {{0, 0, 7}, {0, 0, 14}, 4.6f, 4.6f, 1, 1, glow}, {{5.4f, 0, 2}, {5.4f, 0, 18}, 0.8f, 0.8f, 1, 1, iron}, {{-5.4f, 0, 2}, {-5.4f, 0, 18}, 0.8f, 0.8f, 1, 1, iron}, {{0, 5.4f, 2}, {0, 5.4f, 18}, 0.8f, 0.8f, 1, 1, iron}, {{0, -5.4f, 2}, {0, -5.4f, 18}, 0.8f, 0.8f, 1, 1, iron}, {{0, 0, 19}, {0, 0, 22}, 7, 2, 1, 1, iron}, {{0, -2, 25}, {0, 2, 25}, 1, 1, 1, 1, iron}}, 1.1f, 0.5f);
	case Ware::Bottle: return figure::sculpt(L{{{0, 0, 4}, {0, 0, 15}, 4.6f, 4.8f, 1, 1, glass}, {{0, 0, 15}, {0, 0, 21}, 4.4f, 1.7f, 1, 1, glass}, {{0, 0, 21}, {0, 0, 26}, 1.7f, 1.7f, 1, 1, glass}, {{0, 0, 26}, {0, 0, 28.5f}, 1.4f, 1.5f, 1, 1, rope}}, 0.95f, 1);
	case Ware::Torch: return figure::sculpt(L{{{0, 0, 1}, {0, 0, 46}, 1.7f, 2.1f, 1, 1, wood}, {{0, 0, 45}, {0, 0, 56}, 3.6f, 4.2f, 1, 1, dark * 0.6f}, {{2.5f, 0, 47}, {-2.5f, 1, 50}, 2.6f, 2.6f, 1, 1, rope * 0.5f}}, 1.2f, 1);
	default: return {};
	}
}

figure::Mesh puddle(int which)
{
	figure::Mesh m;
	constexpr int Round = 30;
	const float a = static_cast<float>(which) * 2.1f;
	m.at.push_back({0, 0, 0.35f}); m.out.push_back({0, 0, 1}); m.colour.push_back({1, 1, 1});
	for (int ring = 0; ring < 2; ++ring)
	{
		for (int i = 0; i < Round; ++i)
		{
			const float t = Tau * static_cast<float>(i) / Round, r = 50 * (0.84f + 0.1f * std::sin(3 * t + a) + 0.05f * std::sin(5 * t + 2 * a) + 0.03f * std::sin(9 * t + a)) * (ring ? 1.0f : 0.9f);
			m.at.push_back({r * std::cos(t), r * std::sin(t), ring ? 0.02f : 0.3f});
			m.out.push_back({ring ? 0.5f * std::cos(t) : 0, ring ? 0.5f * std::sin(t) : 0, ring ? 0.85f : 1});
			m.colour.push_back({1, 1, 1});
		}
	}
	for (int i = 0; i < Round; ++i)
	{
		const int j = (i + 1) % Round;
		// Front faces run clockwise, seen from above.
		for (const int k : {0, 1 + j, 1 + i, 1 + i, 1 + j, 1 + Round + i, 1 + j, 1 + Round + j, 1 + Round + i}) { m.faces.push_back(k); }
	}
	return m;
}

figure::Mesh shard(int which, bool glass)
{
	const float w = static_cast<float>(which % 4), thick = glass ? 0.25f : 0.8f;
	const V3 colour = glass ? V3{0.12f, 0.24f, 0.16f} : V3{0.34f, 0.16f, 0.085f};
	figure::Mesh m;
	const V3 rim[] = {{-4 - w, -2, 0}, {1, -4 + w * 0.5f, 0}, {5, 1 + w, 0}, {-1 - w * 0.5f, 4, 0}};
	for (int side = 0; side < 2; ++side)
	{
		const float z = side ? thick : -thick;
		const int first = static_cast<int>(m.at.size());
		for (V3 p : rim) { m.at.push_back({p.x, p.y, z}); m.out.push_back({0, 0, side ? 1.0f : -1.0f}); m.colour.push_back(colour); }
		if (side) { for (const int k : {0, 2, 1, 0, 3, 2}) { m.faces.push_back(first + k); } }
		else { for (const int k : {0, 1, 2, 0, 2, 3}) { m.faces.push_back(first + k); } }
	}
	return m;
}
}  // namespace hz::react
