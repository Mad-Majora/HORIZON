#include "HorizonHeavens.h"

#include "HorizonClay.h"

#include <algorithm>
#include <cmath>

namespace hz::heavens
{
namespace
{
using figure::Mesh;
using figure::V3;
constexpr float Tau = 6.2831853f, Radius = 1000;

float grain(int x, int y, int z)
{
	uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(z) * 2147483647u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
float drift(float px, float py, float pz)
{
	const float fx = std::floor(px), fy = std::floor(py), fz = std::floor(pz);
	const int x = static_cast<int>(fx), y = static_cast<int>(fy), z = static_cast<int>(fz);
	auto s = [](float v) { return v * v * (3 - 2 * v); };
	auto l = [](float a, float b, float k) { return a + (b - a) * k; };
	const float u = s(px - fx), v = s(py - fy), w = s(pz - fz);
	return l(l(l(grain(x, y, z), grain(x + 1, y, z), u), l(grain(x, y + 1, z), grain(x + 1, y + 1, z), u), v), l(l(grain(x, y, z + 1), grain(x + 1, y, z + 1), u), l(grain(x, y + 1, z + 1), grain(x + 1, y + 1, z + 1), u), v), w);
}
float ease(float from, float to, float v) { const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f); return t * t * (3 - 2 * t); }

/** How far a point of the sphere is from the crack, and its branches. */
float toCrack(V3 p)
{
	// It runs from top to bottom, jagged, and dies away before it gets round the back.
	const float z = p.z;
	auto jag = [](float at, float seed) { return 0.3f * (drift(at * 2.1f, seed, 0) - 0.5f) + 0.16f * (drift(at * 6.3f, seed + 7, 0) - 0.5f) + 0.07f * (drift(at * 17, seed + 3, 0) - 0.5f); };
	float d = p.x < 0 ? 9.0f : std::fabs(p.y - (0.16f + 0.2f * z + jag(z, 2)));
	d += 0.25f * ease(0.72f, 1.0f, std::fabs(z + 0.08f));
	if (p.x > 0 && p.y > 0.1f) { d = std::min(d, std::fabs(z - (0.28f + 0.5f * (p.y - 0.2f) + jag(p.y, 11))) + 0.16f * ease(0.3f, 0.85f, p.y)); }
	if (p.x > 0 && p.y < 0.12f) { d = std::min(d, std::fabs(z - (-0.24f + 0.55f * (p.y + 0.1f) + jag(p.y, 23))) + 0.16f * ease(-0.1f, -0.75f, p.y)); }
	return d;
}
}

Mesh moon(bool cracked)
{
	Mesh m;
	const int rings = cracked ? 110 : 36, around = rings * 2;
	for (int r = 0; r <= rings; ++r)
	{
		for (int a = 0; a <= around; ++a)
		{
			const float down = Tau / 2 * static_cast<float>(r) / static_cast<float>(rings), turn = Tau * static_cast<float>(a) / static_cast<float>(around);
			const V3 way{std::sin(down) * std::cos(turn), std::sin(down) * std::sin(turn), std::cos(down)};
			const float s = cracked ? 0.0f : 40.0f, seas = drift(way.x * 1.7f + 5 + s, way.y * 1.7f + 5, way.z * 1.7f + 5) * 0.65f + drift(way.x * 4.1f + 9, way.y * 4.1f + 9 + s, way.z * 4.1f + 9) * 0.35f, dust = drift(way.x * 13 + 20, way.y * 13 + 20, way.z * 13 + 20);
			const float dark = ease(0.5f, 0.64f, seas);
			V3 c = V3{0.62f, 0.6f, 0.56f} * (1 - 0.42f * dark) * (0.86f + 0.28f * dust);
			if (!cracked) { c = {c.x * 0.95f, c.y * 0.82f, c.z * 0.7f}; }
			float high = 1;
			if (cracked)
			{
				const float d = toCrack(way), wide = 0.055f * (1 - 0.5f * std::fabs(way.z));
				high -= 0.05f * ease(wide, wide * 0.3f, d);
				// Pale broken edges, and a darkness inside with something faint still glowing in it.
				const float inside = ease(wide, wide * 0.45f, d), edge = ease(wide * 2.6f, wide, d) * (1 - inside);
				c = c * (1 + 0.35f * edge);
				c = c * (1 - inside) + V3{0.035f, 0.045f, 0.08f} * inside;
			}
			m.at.push_back(way * (Radius * high)); m.out.push_back(way); m.colour.push_back(c);
		}
	}
	for (int r = 0; r < rings; ++r)
	{
		for (int a = 0; a < around; ++a)
		{
			const int32_t i = r * (around + 1) + a, below = i + around + 1;
			for (int32_t k : {i, i + 1, below, i + 1, below + 1, below}) { m.faces.push_back(k); }
		}
	}
	return m;
}

Mesh stars()
{
	Mesh m;
	clay::Dice dice(227);
	const V3 over = clay::unit({0.35f, 0.5f, 0.79f});  // what the pale river of far stars goes round
	for (int i = 0; i < 4200; ++i)
	{
		V3 way = clay::any(dice);
		const bool far = i >= 1500;
		if (far) { way = clay::unit(way - over * (clay::dot(way, over) * (1 - 0.3f * dice()))); }
		const float luck = dice(), bright = far ? 0.12f + 0.3f * luck * luck : 0.18f + 1.5f * std::pow(luck, 7.0f), size = Radius * (far ? 0.00075f : 0.0009f + 0.0016f * std::pow(luck, 7.0f)), hue = dice();
		const V3 colour = (hue < 0.2f ? V3{1, 0.78f, 0.55f} : hue < 0.55f ? V3{0.7f, 0.82f, 1} : V3{1, 0.97f, 0.9f}) * bright;
		const V3 side = clay::unit(clay::cross(way, std::fabs(way.z) > 0.9f ? V3{1, 0, 0} : V3{0, 0, 1})) * size, up = clay::unit(clay::cross(side, way)) * size, at = way * Radius;
		clay::quad(m, at - side, at + up, at + side, at - up, way * -1, colour);
	}
	return m;
}

Mesh ring()
{
	Mesh m;
	// Tipped, so that it is seen as a long oval.
	const V3 up{0.27f, -0.33f, 0.905f}, x{0.9584f, 0.0f, -0.2859f}, y{up.y * x.z - up.z * x.y, up.z * x.x - up.x * x.z, up.x * x.y - up.y * x.x};
	constexpr int Around = 160;
	const float bands[][3] = {{1.34f, 1.42f, 0.2f}, {1.45f, 1.6f, 0.42f}, {1.61f, 1.78f, 0.55f}, {1.84f, 2.0f, 0.36f}, {2.03f, 2.06f, 0.2f}, {2.14f, 2.18f, 0.16f}};
	for (const auto& band : bands)
	{
		const int32_t first = static_cast<int32_t>(m.at.size());
		for (int a = 0; a <= Around; ++a)
		{
			const float t = Tau * static_cast<float>(a) / Around, shade = band[2] * (0.8f + 0.4f * drift(std::cos(t) * 6 + 9, std::sin(t) * 6 + 9, band[0] * 20));
			const V3 way = x * std::cos(t) + y * std::sin(t);
			for (int e = 0; e < 2; ++e) { m.at.push_back(way * (Radius * band[e])); m.out.push_back(up); m.colour.push_back(V3{0.95f, 0.9f, 0.82f} * (shade * (e ? 0.85f : 1.0f))); }
		}
		for (int a = 0; a < Around; ++a) { const int32_t i = first + a * 2; for (int32_t k : {i, i + 1, i + 2, i + 1, i + 3, i + 2}) { m.faces.push_back(k); } }
	}
	return m;
}
}
