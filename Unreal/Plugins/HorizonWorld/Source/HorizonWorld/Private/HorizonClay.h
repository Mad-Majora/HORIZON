#pragma once

// What everything built or grown is put together from: limbs, leaves, lumps and stones. Plain C++ in metres, Z up.

#include "HorizonFigure.h"

#include <algorithm>
#include <cmath>

namespace hz::clay
{
using figure::Mesh;
using figure::V3;
inline constexpr float Tau = 6.2831853f;

struct Dice  // the same numbers on every machine
{
	uint32_t s;
	explicit Dice(uint32_t seed) : s(seed * 2654435761u + 77u) { next(); next(); }
	uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
	float operator()() { return static_cast<float>(next() >> 8) / 16777216.0f; }
	float operator()(float a, float b) { return a + (b - a) * (*this)(); }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 unit(V3 a) { const float l = std::sqrt(dot(a, a)); return l > 1e-6f ? a * (1 / l) : V3{0, 0, 1}; }
inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline V3 round(float turn, float reach, float z = 0) { return {std::cos(turn) * reach, std::sin(turn) * reach, z}; }
inline V3 any(Dice& d) { const float z = d(-1, 1), a = d(0, Tau), r = std::sqrt(std::max(0.0f, 1 - z * z)); return {r * std::cos(a), r * std::sin(a), z}; }

inline int32_t put(Mesh& m, V3 at, V3 out, V3 colour) { m.at.push_back(at); m.out.push_back(out); m.colour.push_back(colour); return static_cast<int32_t>(m.at.size()) - 1; }
/** Turned so that its front looks the way its corners' normals point. Front faces run clockwise. */
inline void face(Mesh& m, int32_t a, int32_t b, int32_t c)
{
	auto P = [&](int32_t i) { return m.at[static_cast<size_t>(i)]; };
	auto N = [&](int32_t i) { return m.out[static_cast<size_t>(i)]; };
	if (dot(cross(P(c) - P(a), P(b) - P(a)), N(a) + N(b) + N(c)) < 0) { std::swap(b, c); }
	m.faces.insert(m.faces.end(), {a, b, c});
}
inline void quad(Mesh& m, V3 a, V3 b, V3 c, V3 d, V3 out, V3 colour)  // round the edge
{
	const int32_t i = put(m, a, out, colour), j = put(m, b, out, colour), k = put(m, c, out, colour), l = put(m, d, out, colour);
	face(m, i, j, k); face(m, i, k, l);
}
/** A tapering, slightly bent limb. */
inline void limb(Mesh& m, V3 from, V3 to, float wide, float narrow, int around, V3 colour, V3 sag = {})
{
	const V3 way = unit(to - from), side = unit(cross(way, std::fabs(way.z) > 0.9f ? V3{1, 0, 0} : V3{0, 0, 1})), over = cross(side, way);
	constexpr int Steps = 3;
	const int32_t first = static_cast<int32_t>(m.at.size());
	for (int s = 0; s <= Steps; ++s)
	{
		const float t = static_cast<float>(s) / Steps, r = wide + (narrow - wide) * t;
		const V3 mid = mix(from, to, t) + sag * (4 * t * (1 - t));
		for (int a = 0; a < around; ++a) { const float w = Tau * static_cast<float>(a) / static_cast<float>(around); const V3 out = side * std::cos(w) + over * std::sin(w); put(m, mid + out * r, out, colour * (0.8f + 0.25f * static_cast<float>(a % 2))); }
	}
	for (int s = 0; s < Steps; ++s)
	{
		for (int a = 0; a < around; ++a)
		{
			const int32_t i = first + s * around + a, j = first + s * around + (a + 1) % around;
			face(m, i, j, i + around); face(m, j, j + around, i + around);
		}
	}
}

/** One leaf: a bent diamond. Lit as part of the crown it belongs to, so the whole reads as brush strokes and not as litter. */
inline void leaf(Mesh& m, V3 at, V3 along, V3 lit, float length, float width, V3 colour)
{
	const V3 way = unit(along), side = unit(cross(way, lit)) * (width / 2), tip = at + way * length, mid = at + way * (length * 0.45f) + unit(lit) * (length * 0.1f);
	const int32_t a = put(m, at, lit, colour * 0.85f), b = put(m, mid - side, lit, colour), c = put(m, tip, lit, colour * 1.12f), d = put(m, mid + side, lit, colour);
	face(m, a, b, c); face(m, a, c, d);
}

/** The lumpy mass that a crown is made of. */
inline void blob(Mesh& m, Dice& d, V3 middle, V3 size, int rings, int around, V3 tint = {1, 1, 1}, float uneven = 0.14f, float bright = 1)
{
	const int32_t first = static_cast<int32_t>(m.at.size());
	const float o1 = d(0, Tau), o2 = d(0, Tau);
	for (int r = 0; r <= rings; ++r)
	{
		for (int a = 0; a < around; ++a)
		{
			const float down = Tau / 2 * static_cast<float>(r) / static_cast<float>(rings), turn = Tau * (static_cast<float>(a) + 0.5f * static_cast<float>(r % 2)) / static_cast<float>(around);
			const V3 way{std::sin(down) * std::cos(turn), std::sin(down) * std::sin(turn), std::cos(down)};
			const float swell = std::sin(way.x * 4 + o1) * std::sin(way.y * 4 + o2) * std::cos(way.z * 3 + o1), k = 1 + uneven * (swell + d(-0.5f, 0.5f));
			// Hollows are darker than the parts that stand out.
			put(m, middle + V3{way.x * size.x * k, way.y * size.y * k, way.z * size.z * k}, unit(way + any(d) * 0.3f + V3{0, 0, 0.2f}), tint * (bright * (0.68f + 0.26f * way.z + 0.22f * swell + 0.1f * d())));
		}
	}
	for (int r = 0; r < rings; ++r)
	{
		for (int a = 0; a < around; ++a)
		{
			const int32_t i = first + r * around + a, j = first + r * around + (a + 1) % around;
			if (r > 0) { face(m, i, j, i + around); }
			if (r < rings - 1) { face(m, j, j + around, i + around); }
		}
	}
}

/** A cloud of leaves: a full, lumpy mass, with leaves laid over it like strokes of a brush and a few standing off its edge. */
inline void cloud(Mesh& m, Dice& d, V3 middle, V3 size, int leaves, float leafSize, V3 tint = {1, 1, 1})
{
	blob(m, d, middle, size * 0.52f, 4, 6, tint, 0.2f, 0.42f);
	for (int i = 0; i < leaves; ++i)
	{
		const V3 way = any(d);
		const float in = 0.66f + 0.42f * d();
		const V3 at = middle + V3{way.x * size.x * in, way.y * size.y * in, way.z * size.z * in};
		const V3 slope = unit(cross(way, any(d))), along = unit(slope + way * d(0.0f, 0.4f) + V3{0, 0, -0.35f});
		const float light = 0.66f + 0.26f * way.z + 0.34f * d() + 0.5f * (in - 0.85f);
		leaf(m, at, along, unit(way + V3{0, 0, 0.35f} + any(d) * 0.2f), leafSize * d(0.65f, 1.25f), leafSize * d(0.4f, 0.62f), {tint.x * light * (0.95f + 0.2f * d()), tint.y * light, tint.z * light * (0.8f + 0.3f * d())});
	}
}

/** One dressed stone, a little out of true. Turn is about the upright. */
inline void block(Mesh& m, Dice& d, V3 middle, V3 half, float turn, V3 colour, float worn = 0.07f, V3 lean = {0, 0, 1}, float moss = 0.45f)
{
	const V3 z = unit(lean), x = unit(cross(V3{-std::sin(turn), std::cos(turn), 0}, z)), y = cross(z, x);
	V3 c[8];
	for (int i = 0; i < 8; ++i)
	{
		const float r = worn * std::min({half.x, half.y, half.z}) * 2;
		c[i] = middle + x * ((i & 1 ? half.x : -half.x) + d(-r, r)) + y * ((i & 2 ? half.y : -half.y) + d(-r, r)) + z * ((i & 4 ? half.z : -half.z) + d(-r, r));
	}
	const V3 paint = colour * d(0.78f, 1.18f);
	const int sides[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6}};
	const V3 outs[6] = {x * -1, x, y * -1, y, z * -1, z};
	for (int s = 0; s < 6; ++s) { quad(m, c[sides[s][0]], c[sides[s][1]], c[sides[s][2]], c[sides[s][3]], outs[s], s == 5 ? mix(paint, {0.12f, 0.17f, 0.06f}, moss) : paint * (s == 4 ? 0.7f : 1.0f)); }
}
}  // namespace hz::clay
