#include "HorizonPlants.h"

#include <algorithm>
#include <cmath>

namespace hz::plants
{
namespace
{
using figure::Lump;
constexpr float Tau = 6.2831853f;

struct Dice  // the same numbers on every machine
{
	uint32_t s;
	explicit Dice(uint32_t seed) : s(seed * 2654435761u + 77u) { next(); next(); }
	uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
	float operator()() { return static_cast<float>(next() >> 8) / 16777216.0f; }
	float operator()(float a, float b) { return a + (b - a) * (*this)(); }
};
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) { const float l = std::sqrt(dot(a, a)); return l > 1e-6f ? a * (1 / l) : V3{0, 0, 1}; }
V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
V3 round(float turn, float reach, float z = 0) { return {std::cos(turn) * reach, std::sin(turn) * reach, z}; }
V3 any(Dice& d) { const float z = d(-1, 1), a = d(0, Tau), r = std::sqrt(std::max(0.0f, 1 - z * z)); return {r * std::cos(a), r * std::sin(a), z}; }

int32_t put(Mesh& m, V3 at, V3 out, V3 colour) { m.at.push_back(at); m.out.push_back(out); m.colour.push_back(colour); return static_cast<int32_t>(m.at.size()) - 1; }
/** Turned so that its front looks the way its corners' normals point. Front faces run clockwise. */
void face(Mesh& m, int32_t a, int32_t b, int32_t c)
{
	auto P = [&](int32_t i) { return m.at[static_cast<size_t>(i)]; };
	auto N = [&](int32_t i) { return m.out[static_cast<size_t>(i)]; };
	if (dot(cross(P(c) - P(a), P(b) - P(a)), N(a) + N(b) + N(c)) < 0) { std::swap(b, c); }
	m.faces.insert(m.faces.end(), {a, b, c});
}
void quad(Mesh& m, V3 a, V3 b, V3 c, V3 d, V3 out, V3 colour)  // round the edge
{
	const int32_t i = put(m, a, out, colour), j = put(m, b, out, colour), k = put(m, c, out, colour), l = put(m, d, out, colour);
	face(m, i, j, k); face(m, i, k, l);
}
/** A tapering, slightly bent limb. */
void limb(Mesh& m, V3 from, V3 to, float wide, float narrow, int around, V3 colour, V3 sag = {})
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
void leaf(Mesh& m, V3 at, V3 along, V3 lit, float length, float width, V3 colour)
{
	const V3 way = unit(along), side = unit(cross(way, lit)) * (width / 2), tip = at + way * length, mid = at + way * (length * 0.45f) + unit(lit) * (length * 0.1f);
	const int32_t a = put(m, at, lit, colour * 0.85f), b = put(m, mid - side, lit, colour), c = put(m, tip, lit, colour * 1.12f), d = put(m, mid + side, lit, colour);
	face(m, a, b, c); face(m, a, c, d);
}

/** The lumpy mass that a crown is made of. */
void blob(Mesh& m, Dice& d, V3 middle, V3 size, int rings, int around, V3 tint = {1, 1, 1}, float uneven = 0.14f, float bright = 1)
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
void cloud(Mesh& m, Dice& d, V3 middle, V3 size, int leaves, float leafSize, V3 tint = {1, 1, 1})
{
	blob(m, d, middle, size * 0.76f, 5, 7, tint, 0.22f, 0.74f);
	for (int i = 0; i < leaves; ++i)
	{
		const V3 way = any(d);
		const float in = 0.86f + 0.24f * d() * d();
		const V3 at = middle + V3{way.x * size.x * in, way.y * size.y * in, way.z * size.z * in};
		const V3 slope = unit(cross(way, any(d))), along = unit(slope + way * d(0.0f, 0.4f) + V3{0, 0, -0.35f});
		const float light = 0.66f + 0.26f * way.z + 0.34f * d() + 0.5f * (in - 0.85f);
		leaf(m, at, along, unit(way + V3{0, 0, 0.35f} + any(d) * 0.2f), leafSize * d(0.65f, 1.25f), leafSize * d(0.4f, 0.62f), {tint.x * light * (0.95f + 0.2f * d()), tint.y * light, tint.z * light * (0.8f + 0.3f * d())});
	}
}

/** One dressed stone, a little out of true. Turn is about the upright. */
void block(Mesh& m, Dice& d, V3 middle, V3 half, float turn, V3 colour, float worn = 0.07f, V3 lean = {0, 0, 1})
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
	for (int s = 0; s < 6; ++s) { quad(m, c[sides[s][0]], c[sides[s][1]], c[sides[s][2]], c[sides[s][3]], outs[s], s == 5 ? mix(paint, {0.12f, 0.17f, 0.06f}, 0.45f) : paint * (s == 4 ? 0.7f : 1.0f)); }
}

float grain(int x, int y, int z)
{
	uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + static_cast<uint32_t>(z) * 2147483647u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
/** Smooth noise from 0 to 1. */
float drift(V3 p)
{
	const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
	const int x = static_cast<int>(fx), y = static_cast<int>(fy), z = static_cast<int>(fz);
	auto s = [](float v) { return v * v * (3 - 2 * v); };
	const float u = s(p.x - fx), v = s(p.y - fy), w = s(p.z - fz);
	auto l = [](float a, float b, float k) { return a + (b - a) * k; };
	return l(l(l(grain(x, y, z), grain(x + 1, y, z), u), l(grain(x, y + 1, z), grain(x + 1, y + 1, z), u), v), l(l(grain(x, y, z + 1), grain(x + 1, y, z + 1), u), l(grain(x, y + 1, z + 1), grain(x + 1, y + 1, z + 1), u), v), w);
}

/** Breaks a sculpted shape into rock: beds of stone lying on each other, split by cracks, with facets that catch the light. */
void weather(Mesh& m, float rough, V3 light, V3 dark)
{
	std::vector<float> tone(m.at.size());
	for (size_t i = 0; i < m.at.size(); ++i)
	{
		const V3 p = m.at[i];
		const float bed = p.z / 5.2f + 1.3f * drift(p * 0.04f) + 0.1f * std::sin(p.x * 0.21f) + 0.1f * std::sin(p.y * 0.17f), floor_ = std::floor(bed), in = bed - floor_;
		const float qx = p.x * 0.8f + p.y * 0.6f, qy = p.y * 0.8f - p.x * 0.6f;
		const float block_ = drift({qx * 0.17f, qy * 0.17f, floor_ * 7.3f}), lump = drift(p * 0.13f), crack = std::fabs(drift({qx * 0.19f + 9, qy * 0.19f, p.z * 0.03f}) - 0.5f);
		const float cut_ = std::max(0.0f, 1 - crack * 9), seam = std::max(0.0f, 1 - in * 4);
		m.at[i] = p + V3{m.out[i].x, m.out[i].y, m.out[i].z * 0.35f} * (rough * (2.2f * (lump - 0.5f) + 3.4f * (block_ - 0.5f) - 1.3f * cut_ - 0.7f * seam));
		tone[i] = std::clamp(0.34f + 0.4f * grain(static_cast<int>(floor_), 3, 5) + 0.45f * (block_ - 0.5f) + 0.5f * (lump - 0.5f) - 0.5f * cut_ - 0.25f * seam, 0.0f, 1.0f);
	}
	std::vector<V3> soft(m.at.size());
	for (size_t f = 0; f + 2 < m.faces.size(); f += 3)
	{
		const size_t a = static_cast<size_t>(m.faces[f]), b = static_cast<size_t>(m.faces[f + 1]), c = static_cast<size_t>(m.faces[f + 2]);
		const V3 n = cross(m.at[c] - m.at[a], m.at[b] - m.at[a]);
		soft[a] = soft[a] + n; soft[b] = soft[b] + n; soft[c] = soft[c] + n;
	}
	Mesh cutUp;
	for (size_t f = 0; f + 2 < m.faces.size(); f += 3)
	{
		const size_t i[3] = {static_cast<size_t>(m.faces[f]), static_cast<size_t>(m.faces[f + 1]), static_cast<size_t>(m.faces[f + 2])};
		const V3 flat = unit(cross(m.at[i[2]] - m.at[i[0]], m.at[i[1]] - m.at[i[0]]));
		const float stroke = 0.95f + 0.1f * grain(static_cast<int>(f / 6), 1, 1);
		int32_t v[3];
		for (int k = 0; k < 3; ++k)
		{
			const V3 n = unit(unit(soft[i[k]]) * 0.72f + flat * 0.28f);
			// Moss grows on what lies flat.
			v[k] = put(cutUp, m.at[i[k]], n, mix(mix(dark, light, tone[i[k]]) * stroke, {0.12f, 0.17f, 0.05f}, std::clamp((n.z - 0.66f) * 5, 0.0f, 0.85f)));
		}
		face(cutUp, v[0], v[1], v[2]);
	}
	m = std::move(cutUp);
}

const V3 Bark{0.105f, 0.07f, 0.042f}, Pale{0.5f, 0.47f, 0.41f}, Red{0.2f, 0.1f, 0.055f}, Old{0.2f, 0.18f, 0.16f};
}  // namespace

Plant tree(Tree kind, int which, bool far)
{
	Plant p;
	Dice d(static_cast<uint32_t>(kind) * 97u + static_cast<uint32_t>(which) * 13u + 5u);
	const int around = far ? 4 : 7;
	switch (kind)
	{
	case Tree::Oak:
	{
		const V3 bend{d(-0.5f, 0.5f), d(-0.5f, 0.5f), 0}, fork{bend.x * 1.4f, bend.y * 1.4f, 3.4f};
		limb(p.wood, {0, 0, -0.5f}, fork, 0.46f, 0.3f, around, Bark, bend * 0.4f);
		if (!far) { for (int i = 0; i < 5; ++i) { const float a = Tau * (static_cast<float>(i) + d()) / 5; limb(p.wood, round(a, 0.15f, 0.8f), round(a, 1.0f, -0.25f), 0.22f, 0.1f, 4, Bark); } }
		if (far)
		{
			for (int i = 0; i < 5; ++i)
			{
				const float a = Tau * (static_cast<float>(i) + d(0, 0.5f)) / 4, s = i == 0 ? 2.5f : d(1.7f, 2.2f);
				blob(p.leaf, d, V3{fork.x, fork.y, 0} + round(a, i == 0 ? 0.3f : d(1.7f, 2.4f), i == 0 ? 7.7f : d(5.2f, 6.6f)), {s * 1.2f, s * 1.2f, s * 0.95f}, 4, 7, {1, 1, 1}, 0.24f, 0.88f);
			}
			break;
		}
		// Many small clouds over a dome, so that the crown has no plain outline.
		constexpr int Clumps = 13;
		for (int i = 0; i < Clumps; ++i)
		{
			const float a = Tau * 0.382f * static_cast<float>(i) + d(-0.3f, 0.3f), f = (static_cast<float>(i) + 0.4f) / Clumps, out = 3.1f * std::sqrt(f) * d(0.85f, 1.12f), s = d(1.15f, 1.65f);
			const V3 at = V3{fork.x, fork.y, 0} + round(a, out, 8.5f - 3.3f * f * f + d(-0.45f, 0.45f));
			if (i % 2) { limb(p.wood, fork, mix(fork, at, 0.85f), 0.17f, 0.05f, 5, Bark, {0, 0, -0.3f}); }
			cloud(p.leaf, d, at, {s * 1.2f, s * 1.2f, s * 0.82f}, 165, 0.6f, V3{1, 1, 1} * d(0.86f, 1.12f));
		}
		break;
	}
	case Tree::Birch:
	{
		const V3 top{d(-0.7f, 0.7f), d(-0.7f, 0.7f), 9.0f};
		limb(p.wood, {0, 0, -0.5f}, top, 0.19f, 0.05f, around, Pale, {top.x * -0.4f, top.y * -0.4f, 0});
		const int crowns = far ? 3 : 9;
		for (int i = 0; i < crowns; ++i)
		{
			const float up = far ? 4.9f + 1.8f * static_cast<float>(i) : 3.7f + 0.68f * static_cast<float>(i), a = Tau * (0.38f * static_cast<float>(i) + d(0, 0.2f)), s = far ? 1.6f - 0.25f * static_cast<float>(i) : (1.35f - 0.085f * static_cast<float>(i)) * d(0.85f, 1.15f);
			const V3 at = top * (up / 9.0f) + round(a, far ? 0.2f : 0.62f);
			if (far) { blob(p.leaf, d, at, {s, s, s * 1.15f}, 4, 6, {1, 1, 1}, 0.24f, 0.88f); }
			else { limb(p.wood, top * ((up - 0.9f) / 9.0f), at, 0.06f, 0.02f, 4, Pale); cloud(p.leaf, d, {at.x, at.y, up}, {s, s, s * 0.8f}, 100, 0.42f, V3{1, 1, 1} * d(0.86f, 1.12f)); }
		}
		break;
	}
	case Tree::Pine:  // tall and bare below, with flat green tables above
	{
		const V3 top{d(-1.0f, 1.0f), d(-1.0f, 1.0f), 9.3f};
		limb(p.wood, {0, 0, -0.5f}, top, 0.33f, 0.13f, around, Red, {top.x * -0.5f, top.y * -0.5f, 0});
		const int tables = far ? 3 : 6;
		for (int i = 0; i < tables; ++i)
		{
			const float f = static_cast<float>(i) / static_cast<float>(tables - 1), up = 5.9f + 3.9f * f, a = Tau * (0.41f * static_cast<float>(i) + d(0, 0.15f)), out = i == tables - 1 ? 0.1f : 1.9f - 0.9f * f, s = 1.95f - 0.35f * f;
			const V3 stem = top * ((up - 0.7f) / 9.3f), at = V3{stem.x, stem.y, up} + round(a, out);
			if (far) { blob(p.leaf, d, at, {s * 1.25f, s * 1.25f, 0.75f}, 3, 6, {1, 1, 1}, 0.24f, 0.88f); }
			else { limb(p.wood, stem, at, 0.11f, 0.04f, 4, Red, {0, 0, -0.15f}); cloud(p.leaf, d, at, {s, s, 0.62f}, 200, 0.46f); }
		}
		break;
	}
	case Tree::Fir:
	{
		limb(p.wood, {0, 0, -0.5f}, {0, 0, 9.4f}, 0.27f, 0.04f, around, Bark);
		const int skirts = far ? 5 : 11;
		for (int i = 0; i < skirts; ++i)
		{
			const float f = static_cast<float>(i) / static_cast<float>(skirts), up = 1.3f + 8.6f * f, reach = 2.35f * std::pow(1 - f, 0.8f) + 0.25f;
			if (far)
			{
				// A ragged cone.
				const float height = 3.4f - 1.4f * f;
				const int32_t tip = put(p.leaf, {0, 0, up + height}, {0, 0, 1}, {1.05f, 1.05f, 1.05f});
				for (int a = 0; a < 7; ++a) { const float t = Tau * (static_cast<float>(a) + 0.5f * static_cast<float>(i % 2)) / 7; put(p.leaf, round(t, reach * d(0.85f, 1.2f), up - d(0, 0.4f)), unit(round(t, 1, 0.55f)), V3{1, 1, 1} * d(0.55f, 0.85f)); }
				for (int a = 0; a < 7; ++a) { face(p.leaf, tip, tip + 1 + a, tip + 1 + (a + 1) % 7); }
				continue;
			}
			// Boughs that droop, each a spine with needles to both sides.
			const int boughs = 8 - i / 3;
			for (int b = 0; b < boughs; ++b)
			{
				const float t = Tau * (static_cast<float>(b) + 0.5f * static_cast<float>(i % 2) + d(-0.2f, 0.2f)) / static_cast<float>(boughs), r = reach * d(0.8f, 1.15f);
				const V3 way = round(t, 1), side{-way.y, way.x, 0}, root{0, 0, up + 0.15f * r}, lit = unit(way + V3{0, 0, 0.8f});
				const int pieces = std::max(3, static_cast<int>(r * 3.2f));
				for (int k = 0; k < pieces; ++k)
				{
					const float s = (static_cast<float>(k) + 0.35f) / static_cast<float>(pieces), drop = -0.34f * r * s * s - 0.08f * r * s, wide = 0.75f * (1.15f - s) * (0.45f + 0.25f * r);
					const V3 at = root + way * (r * s) + V3{0, 0, drop};
					const float light = 0.5f + 0.5f * s + d(-0.08f, 0.14f);
					for (int e = -1; e <= 1; e += 2) { leaf(p.leaf, at, way * 0.75f + side * (static_cast<float>(e) * 0.9f) + V3{0, 0, -0.32f}, lit, wide * 1.6f, wide * 0.72f, V3{1, 1, 1} * light); }
				}
				leaf(p.leaf, root + way * (r * 0.72f) + V3{0, 0, -0.24f * r}, way + V3{0, 0, -0.5f}, lit, 0.36f * r + 0.15f, 0.3f, {1.15f, 1.15f, 1.0f});
			}
		}
		if (!far) { leaf(p.leaf, {0, 0, 9.2f}, {0, 0, 1}, {0.5f, 0, 0.8f}, 1.0f, 0.3f, {1.1f, 1.1f, 1}); leaf(p.leaf, {0, 0, 9.2f}, {0, 0, 1}, {0, 0.5f, 0.8f}, 1.0f, 0.3f, {1.1f, 1.1f, 1}); }
		break;
	}
	default:  // a dead one
	{
		const V3 top{d(-0.8f, 0.8f), d(-0.8f, 0.8f), 7.2f};
		limb(p.wood, {0, 0, -0.5f}, top, 0.36f, 0.09f, around, Old, {0.3f, 0.2f, 0});
		for (int i = 0; i < (far ? 3 : 8); ++i)
		{
			const float up = d(2.6f, 6.6f), a = d(0, Tau), len = (7.6f - up) * d(0.35f, 0.6f);
			const V3 from = top * (up / 7.2f), to = from + round(a, len, len * d(0.3f, 0.9f));
			limb(p.wood, from, to, 0.13f, 0.03f, 4, Old, {0, 0, -0.2f});
			if (!far) { limb(p.wood, mix(from, to, 0.6f), mix(from, to, 0.6f) + round(a + d(-1.2f, 1.2f), len * 0.4f, len * 0.35f), 0.05f, 0.015f, 3, Old); }
		}
		break;
	}
	}
	return p;
}

Plant herb(Herb kind, int which)
{
	Plant p;
	Dice d(static_cast<uint32_t>(kind) * 57u + static_cast<uint32_t>(which) * 31u + 900u);
	auto blade = [&](V3 at, float turn, float tall, float wide, float bend, V3 low, V3 high)
	{
		const V3 way = round(turn, 1), side = V3{-way.y, way.x, 0} * (wide / 2), lit = unit(way * 0.25f + V3{0, 0, 1});
		const V3 mid = at + way * (bend * 0.3f) + V3{0, 0, tall * 0.55f}, tip = at + way * bend + V3{0, 0, tall};
		const int32_t a = put(p.leaf, at - side, lit, low), b = put(p.leaf, at + side, lit, low), c = put(p.leaf, mid - side * 0.8f, lit, mix(low, high, 0.6f)), e = put(p.leaf, mid + side * 0.8f, lit, mix(low, high, 0.6f)), t = put(p.leaf, tip, lit, high);
		face(p.leaf, a, b, c); face(p.leaf, b, e, c); face(p.leaf, c, e, t);
	};
	switch (kind)
	{
	case Herb::Grass:  // a tuft about 70 cm across and up to 45 cm tall
		for (int i = 0; i < 26; ++i)
		{
			const float a = d(0, Tau), r = 0.38f * std::sqrt(d()), g = d(0.9f, 1.15f);
			blade(round(a, r), a + d(-1.2f, 1.2f), d(0.2f, 0.46f), d(0.022f, 0.04f), d(0.05f, 0.24f), {0.72f * g, 0.72f * g, 0.72f * g}, {1.55f * g, 1.45f * g, 1.3f * g});
		}
		break;
	case Herb::Bush:
		for (int i = 0; i < 4; ++i) { const float a = Tau * (static_cast<float>(i) + d()) / 4, s = d(0.45f, 0.7f); cloud(p.leaf, d, round(a, 0.42f, s * 0.75f), {s, s, s * 0.85f}, 130, 0.21f); }
		break;
	case Herb::Fern:
		for (int i = 0; i < 9; ++i)
		{
			const float a = Tau * (static_cast<float>(i) + d(0, 0.6f)) / 9, len = d(0.55f, 0.9f);
			const V3 way = round(a, 1), side{-way.y, way.x, 0};
			for (int k = 0; k < 8; ++k)
			{
				const float s = (static_cast<float>(k) + 0.5f) / 8, w = 0.26f * std::sin(Tau / 2 * (0.12f + 0.85f * s));
				const V3 at = way * (len * s) + V3{0, 0, len * (1.05f * s - 0.95f * s * s) + 0.03f};
				for (int e = -1; e <= 1; e += 2) { leaf(p.leaf, at, side * static_cast<float>(e) + way * 0.45f, unit(way * 0.2f + V3{0, 0, 1}), w, w * 0.42f, V3{1, 1, 1} * (0.7f + 0.5f * s)); }
			}
		}
		break;
	case Herb::Flower:  // a few heads on thin stalks, for a dye that is the colour of the petals
		for (int i = 0; i < 6; ++i)
		{
			const V3 foot = round(d(0, Tau), d(0.05f, 0.4f)), head = foot + V3{d(-0.08f, 0.08f), d(-0.08f, 0.08f), d(0.28f, 0.5f)};
			limb(p.wood, foot, head, 0.006f, 0.005f, 3, {0.09f, 0.17f, 0.04f});
			for (int k = 0; k < 6; ++k) { const float a = Tau * static_cast<float>(k) / 6; leaf(p.leaf, head, round(a, 1, 0.35f), unit(round(a, 0.4f, 1)), 0.055f, 0.045f, {1, 1, 1}); }
			blob(p.wood, d, head + V3{0, 0, 0.01f}, {0.018f, 0.018f, 0.012f}, 3, 5, {0.6f, 0.36f, 0.04f});
		}
		break;
	default:  // reeds at the water's edge
		for (int i = 0; i < 16; ++i)
		{
			const float a = d(0, Tau), r = 0.35f * std::sqrt(d()), tall = d(0.8f, 1.7f);
			blade(round(a, r), a, tall, 0.03f, d(0.08f, 0.35f), {0.7f, 0.7f, 0.7f}, {1.4f, 1.35f, 1.1f});
			if (i % 4 == 0) { limb(p.wood, round(a, r, tall * 0.92f), round(a, r + 0.03f, tall * 0.92f + 0.2f), 0.022f, 0.02f, 5, {0.12f, 0.06f, 0.03f}); }
		}
		break;
	}
	return p;
}

namespace
{
const V3 stone{0.17f, 0.17f, 0.18f}, warm{0.32f, 0.26f, 0.19f}, slate{0.09f, 0.095f, 0.11f}, white{0.62f, 0.6f, 0.55f}, bone{0.62f, 0.56f, 0.44f}, turf{0.1f, 0.18f, 0.04f}, timber{0.12f, 0.075f, 0.04f}, iron{0.05f, 0.045f, 0.045f}, rust{0.24f, 0.09f, 0.04f};

void join(Mesh& to, const Mesh& from)
{
	const int32_t first = static_cast<int32_t>(to.at.size());
	to.at.insert(to.at.end(), from.at.begin(), from.at.end()); to.out.insert(to.out.end(), from.out.begin(), from.out.end()); to.colour.insert(to.colour.end(), from.colour.begin(), from.colour.end());
	for (int32_t f : from.faces) { to.faces.push_back(first + f); }
}
/** A part of a person, cut in stone. Their measures are centimetres and end up this many times as large. */
void carve(Mesh& to, figure::Bit bit, const figure::Joint& at, float times, V3 colour)
{
	Mesh m = figure::shape(bit);
	for (size_t i = 0; i < m.at.size(); ++i)
	{
		m.at[i] = at.point(m.at[i]) * (times / 100); m.out[i] = at.turn(m.out[i]);
		const V3 c = m.colour[i];
		m.colour[i] = colour * (0.75f + 0.25f * std::clamp((c.x + c.y + c.z) / 3, 0.0f, 1.2f));
	}
	join(to, m);
}
/** Rock of any shape. */
void rock(Mesh& to, const std::vector<Lump>& l, float cell, float blend, float rough, V3 light)
{
	Mesh m = figure::sculpt(l, cell, blend);
	weather(m, rough, light, light * 0.5f);
	join(to, m);
}
/** A flat round plate, such as the surface of a pool. */
void plate(Mesh& m, V3 middle, float reach, V3 rim, V3 heart)
{
	const int32_t c = put(m, middle, {0, 0, 1}, heart);
	for (int k = 0; k < 20; ++k) { put(m, middle + round(Tau * static_cast<float>(k) / 20, reach), {0, 0, 1}, rim); }
	for (int k = 0; k < 20; ++k) { face(m, c, c + 1 + k, c + 1 + (k + 1) % 20); }
}
/** A wall of dressed stone from one place to another, that has come down in places. Whole at 1 and gone at 0. */
void wall(Mesh& m, Dice& d, V3 from, V3 to, float high, float thick, V3 colour, float whole)
{
	const V3 way = to - from;
	const float len = std::sqrt(dot(way, way)), turn = std::atan2(way.y, way.x), size = std::max(0.5f, high / 8), off = d(0, Tau);
	const int across = std::max(1, static_cast<int>(len / (size * 2.2f)));
	for (int i = 0; i < across; ++i)
	{
		const float f = (static_cast<float>(i) + 0.5f) / static_cast<float>(across), top = high * std::clamp(whole + (1 - whole) * std::sin(f * 7 + off) + d(-0.1f, 0.1f), 0.0f, 1.0f);
		for (float z = -1.5f; z < top; z += size) { block(m, d, mix(from, to, f) + V3{0, 0, z + size / 2}, {len / static_cast<float>(across) / 2 * 1.02f, thick / 2, size / 2 * 1.03f}, turn, colour, 0.05f); }
	}
}
/** A pointed roof over a square. */
void spire(Mesh& m, V3 foot, float half, float high, V3 colour)
{
	const V3 tip = foot + V3{0, 0, high};
	for (int k = 0; k < 4; ++k)
	{
		const V3 a = foot + round(Tau * (static_cast<float>(k) + 0.5f) / 4, half * 1.4142f), b = foot + round(Tau * (static_cast<float>(k) + 1.5f) / 4, half * 1.4142f), out = unit(round(Tau * (static_cast<float>(k) + 1) / 4, high, half));
		const int32_t i = put(m, a, out, colour), j = put(m, b, out, colour), t = put(m, tip, out, colour * 1.2f);
		face(m, i, j, t);
	}
	quad(m, foot + round(Tau / 8, half * 1.41f), foot + round(Tau * 3 / 8, half * 1.41f), foot + round(Tau * 5 / 8, half * 1.41f), foot + round(Tau * 7 / 8, half * 1.41f), {0, 0, -1}, colour * 0.5f);
}
/** A square tower of whole courses. */
void tower(Mesh& m, Dice& d, V3 foot, float half, float top, float tall, V3 colour, float splitFrom = 1e9f)
{
	const float course = std::max(0.9f, half * 0.35f);
	for (float z = -2; z < tall; z += course)
	{
		const float w = half + (top - half) * std::max(0.0f, z) / tall;
		for (int s = 0; s < 4; ++s)
		{
			const float turn = Tau / 4 * static_cast<float>(s);
			if (z > splitFrom && s < 2 && d() < (z - splitFrom) / (tall - splitFrom) * 1.6f) { continue; }
			block(m, d, foot + round(turn, w * 0.72f, z + course / 2), {w * 0.28f, w, course / 2 * 1.02f}, turn, colour, 0.03f);
		}
	}
}

void keep(Plant& p, Dice& d)
{
	constexpr float Course = 2.0f;
	const float half = 7, tall = d(36, 46), gap = d(0, Tau), slant = d(0.12f, 0.3f);
	for (int c = -3; static_cast<float>(c) * Course < tall; ++c)
	{
		const float z = (static_cast<float>(c) + 0.5f) * Course, in = half * (1 - 0.16f * std::max(0.0f, z) / tall) + (z > tall * 0.72f && z < tall * 0.76f ? 0.8f : 0);
		for (int side = 0; side < 4; ++side)
		{
			const float turn = Tau / 4 * static_cast<float>(side);
			const V3 out = round(turn, 1), along{-out.y, out.x, 0};
			constexpr int Stones = 6;
			for (int s = 0; s < Stones; ++s)
			{
				const float off = (static_cast<float>(s) + 0.5f + (c % 2 ? 0.25f : -0.25f)) / Stones * 2 - 1;
				const V3 at = out * in + along * (off * in) + V3{0, 0, z};
				// The top has come down on one side.
				const float edge = tall * (0.62f + 0.38f * (0.5f + 0.5f * std::cos(std::atan2(at.y, at.x) - gap))) - slant * 10 + 2.6f * std::sin(std::atan2(at.y, at.x) * 9 + gap) + 1.6f * std::sin(std::atan2(at.y, at.x) * 23);
				if (z > edge) { continue; }
				const bool door = side == 0 && std::fabs(off * in) < 2.2f && z < 6, window = (c % 7 == 5) && std::fabs(off) < 0.2f;
				if (door || window) { continue; }
				block(p.wood, d, at, {1.1f, in / Stones * 1.03f, Course / 2 * 1.02f}, turn, slate * (1 + 0.25f * z / tall));
			}
		}
		for (int k = 0; k < 4; ++k)  // buttresses
		{
			const V3 at = round(Tau / 8 + Tau / 4 * static_cast<float>(k), in * 1.38f, z);
			if (z < tall * (0.5f + 0.4f * (0.5f + 0.5f * std::cos(Tau / 8 + Tau / 4 * static_cast<float>(k) - gap)))) { block(p.wood, d, at, {1.7f, 1.7f, Course / 2 * 1.02f}, Tau / 8 + Tau / 4 * static_cast<float>(k), slate * 0.9f); }
		}
	}
	for (int i = 0; i < 44; ++i)  // the outer wall, mostly gone
	{
		const float a = Tau * static_cast<float>(i) / 44, high = 5 * std::max(0.0f, 0.45f + std::sin(a * 3 + gap) * 0.7f + d(-0.2f, 0.2f));
		if (std::fabs(std::remainder(a, Tau)) < 0.16f) { continue; }
		for (float z = -3; z < high; z += 1.6f) { block(p.wood, d, round(a, 27, z), {1.0f, 2.05f, 0.82f}, a, stone * 0.9f); }
	}
	for (int i = 0; i < 40; ++i) { const float a = gap + Tau / 2 + d(-1.1f, 1.1f), s = d(0.4f, 1.5f); block(p.wood, d, round(a, d(12, 30), s * 0.3f), {s, s * d(0.7f, 1.3f), s * 0.7f}, d(0, Tau), slate, 0.12f, unit(any(d) + V3{0, 0, 1.2f})); }
}

void ring(Plant& p, Dice& d)
{
	constexpr int Stones = 14;
	for (int i = 0; i < Stones; ++i)
	{
		const float a = Tau * static_cast<float>(i) / Stones, tall = d(7.5f, 9);
		if (d() < 0.16f) { block(p.wood, d, round(a, 19, 0.5f), {1.0f, 1.3f, 4.2f}, a, warm, 0.12f, unit(round(a + 0.6f, 1, 0.25f))); continue; }
		block(p.wood, d, round(a, 17, tall / 2 - 1.5f), {0.95f, 1.5f, tall / 2 + 1.5f}, a, warm, 0.12f, unit(round(a, d(-0.06f, 0.06f), 1)));
		if (d() < 0.55f) { block(p.wood, d, round(a + Tau / Stones / 2, 17 * std::cos(Tau / Stones / 2), 9.0f), {1.0f, 4.6f, 0.8f}, a + Tau / Stones / 2, warm, 0.08f); }
	}
	for (int i = 0; i < 5; ++i) { const float a = Tau * (static_cast<float>(i) - 2) / 8, tall = 11 + (i == 2 ? 3.5f : 0); block(p.wood, d, round(a, 8, tall / 2 - 1.5f), {1.1f, 1.7f, tall / 2 + 1.5f}, a, warm * 0.9f, 0.1f); }
	block(p.wood, d, {-1, 0, 0.7f}, {1.4f, 2.6f, 0.9f}, 0, stone);
}

void ribs(Plant& p, Dice& d)
{
	std::vector<Lump> l;
	for (int i = 0; i < 9; ++i)
	{
		const float f = static_cast<float>(i) / 8, x = -18 + 36 * f, big = std::sin(Tau / 2 * (0.16f + 0.72f * f));
		l.push_back({{x, 0, 11.5f * big - 5 + 3}, {x + 4.6f, 0, 11.5f * std::sin(Tau / 2 * (0.16f + 0.72f * std::min(1.0f, f + 0.125f))) - 2}, 1.15f, 1.15f, 1, 1, bone * 0.8f});
		if (i == 0 || i == 8) { continue; }
		for (int s = -1; s <= 1; s += 2)
		{
			if (d() < 0.14f) { continue; }
			const float y = static_cast<float>(s) * 9 * big, top = 11.5f * big - 2, bent = d(-1, 1);
			l.push_back({{x, 0, top}, {x + bent * 0.4f, y * 0.75f, top * 0.92f}, 0.8f, 0.72f, 1, 1, bone});
			l.push_back({{x + bent * 0.4f, y * 0.75f, top * 0.92f}, {x + bent, y * 1.12f, top * 0.42f}, 0.72f, 0.62f, 1, 1, bone});
			l.push_back({{x + bent, y * 1.12f, top * 0.42f}, {x + bent * 1.6f, y * 0.92f, -2}, 0.62f, 0.4f, 1, 1, bone * 0.8f});
		}
	}
	// The skull, on its jaw in the grass.
	l.push_back({{25, 0, 3.5f}, {31, 0, 3.4f}, 4.2f, 3.4f, 1, 0.9f, bone}); l.push_back({{31, 0, 2.6f}, {42, 0, 1.0f}, 2.9f, 1.4f, 1.1f, 0.8f, bone});
	for (int s = -1; s <= 1; s += 2)
	{
		const float y = static_cast<float>(s);
		l.push_back({{24, y * 2.6f, 6.4f}, {17, y * 5.6f, 10.5f}, 0.9f, 0.16f, 1, 1, bone * 0.7f});
		l.push_back({{31.6f, y * 3.4f, 4.6f}, {32.4f, y * 3.7f, 4.6f}, 1.25f, 1.1f, 1, 1, {0.05f, 0.04f, 0.03f}, true});
		for (int t = 0; t < 5; ++t) { const float x = 33 + 1.8f * static_cast<float>(t); l.push_back({{x, y * (2.3f - 0.22f * static_cast<float>(t)), 1.0f}, {x + 0.2f, y * (2.3f - 0.22f * static_cast<float>(t)), -0.8f}, 0.42f, 0.12f, 1, 1, {0.8f, 0.74f, 0.6f}}); }
	}
	p.wood = figure::sculpt(l, 0.42f, 0.7f);
}

void arch(Plant& p, float span, float high, bool twin)
{
	std::vector<Lump> l;
	const V3 light = twin ? V3{0.46f, 0.2f, 0.12f} : V3{0.37f, 0.3f, 0.22f};
	for (int i = 0; i < 10; ++i)
	{
		auto along = [&](float f) { const float a = Tau / 2 * f; return V3{-std::cos(a) * span * (1 + 0.12f * std::sin(a * 3)), std::sin(a * 2) * 2.5f, std::pow(std::max(0.0f, std::sin(a)), 0.75f) * high - 4}; };
		const float f = static_cast<float>(i) / 10, thick = 4.6f + 3.6f * std::fabs(f - 0.45f) * 2;
		l.push_back({along(f), along(f + 0.1f), thick, thick * 0.96f, 1.15f, 0.8f});
	}
	l.push_back({{-span * 1.15f, 2, -5}, {-span * 1.05f, 1, high * 0.5f}, 10, 6, 1, 1}); l.push_back({{span * 1.2f, -2, -5}, {span * 1.08f, -1, high * 0.38f}, 9, 5.5f, 1, 1});
	Mesh m = figure::sculpt(l, 1.0f, 3);
	weather(m, 0.75f, light, light * 0.5f);
	join(p.wood, m);
}

void columns(Plant& p, Dice& d)
{
	for (int i = -9; i <= 9; ++i)
	{
		for (int j = -9; j <= 9; ++j)
		{
			const V3 at{(static_cast<float>(i) + 0.5f * static_cast<float>(j)) * 3.4f, static_cast<float>(j) * 2.95f, 0};
			const float from = std::sqrt(at.x * at.x + at.y * at.y), turn = std::atan2(at.y, at.x);
			const float edge = 15 + 5 * std::sin(turn * 2 + 1.7f) + 3 * std::sin(turn * 5);
			if (from > edge) { continue; }
			const float f = 1 - from / edge, tall = 4 + 46 * f * f * (0.75f + 0.25f * std::sin(turn * 3 + 1)) + 7 * std::sqrt(f) + d(-3.5f, 3.5f), wide = 1.98f;
			const V3 lean = unit({at.x * 0.006f, at.y * 0.006f, 1}), paint = mix(V3{0.1f, 0.105f, 0.125f}, V3{0.19f, 0.18f, 0.18f}, d());
			V3 low[6], high[6];
			for (int k = 0; k < 6; ++k) { const V3 rim = at + round(Tau * (static_cast<float>(k) + 0.5f) / 6, wide); low[k] = rim + V3{0, 0, -5}; high[k] = rim + lean * tall; }
			for (int k = 0; k < 6; ++k)
			{
				const int n = (k + 1) % 6;
				const V3 out = round(Tau * (static_cast<float>(k) + 1) / 6, 1);
				quad(p.wood, low[k], low[n], high[n], high[k], out, paint * (0.85f + 0.2f * static_cast<float>(k % 2)));
			}
			const V3 top = mix(paint, {0.13f, 0.19f, 0.05f}, 0.75f);
			const int32_t mid = put(p.wood, at + lean * (tall + 0.25f), {0, 0, 1}, top);
			for (int k = 0; k < 6; ++k) { put(p.wood, high[k], {0, 0, 1}, top); }
			for (int k = 0; k < 6; ++k) { face(p.wood, mid, mid + 1 + k, mid + 1 + (k + 1) % 6); }
		}
	}
}

void elder(Plant& p, Dice& d)
{
	std::vector<Lump> l;
	for (int i = 0; i < 9; ++i) { const float a = Tau * (static_cast<float>(i) + d(0, 0.5f)) / 9, r = d(6, 10); l.push_back({round(a, 1.2f, 4), round(a, r * 0.5f, 0.6f), 1.5f, 0.9f, 1, 1}); l.push_back({round(a, r * 0.5f, 0.6f), round(a + 0.2f, r, -1.4f), 0.9f, 0.5f, 1, 1}); }
	l.push_back({{0, 0, -1}, {0.8f, 0.4f, 9}, 3.4f, 2.3f, 1, 1}); l.push_back({{0.8f, 0.4f, 9}, {0, 0, 17}, 2.3f, 1.9f, 1, 1});
	std::vector<V3> ends;
	for (int i = 0; i < 9; ++i)
	{
		const float a = Tau * (static_cast<float>(i) + d(0, 0.4f)) / 9 * 1.6f, out = d(9, 15), up = d(19, 31);
		const V3 from{0.3f, 0.1f, 11 + 6 * static_cast<float>(i) / 9}, mid = round(a, out * 0.5f, from.z + (up - from.z) * 0.45f), to = round(a, out, up);
		l.push_back({from, mid, 1.3f, 0.85f, 1, 1}); l.push_back({mid, to, 0.85f, 0.35f, 1, 1});
		ends.push_back(to); ends.push_back(mid + V3{0, 0, 5});
	}
	p.wood = figure::sculpt(l, 0.55f, 1.4f);
	for (size_t i = 0; i < p.wood.at.size(); ++i) { const V3 q = p.wood.at[i]; p.wood.colour[i] = Bark * (1.25f + 0.35f * std::sin(std::atan2(q.y, q.x) * 17 + q.z * 0.5f)); }
	for (V3 e : ends) { const float s = d(4.4f, 6.2f); cloud(p.leaf, d, e + V3{0, 0, 1.5f}, {s, s, s * 0.62f}, 560, 1.15f); }
	cloud(p.leaf, d, {0, 0, 33}, {8, 8, 4.4f}, 900, 1.15f);
}

void bow(Mesh& m, Dice& d, V3 left, V3 right, float high, float thick, float wide, V3 colour)  // an arch of cut stones
{
	const V3 mid = (left + right) * 0.5f, half = (right - left) * 0.5f;
	const float turn = std::atan2(half.y, half.x), reach = std::sqrt(dot(half, half));
	constexpr int Stones = 11;
	for (int i = 0; i < Stones; ++i)
	{
		const float a = Tau / 2 * (static_cast<float>(i) + 0.5f) / Stones, along = -std::cos(a), up = std::sin(a);
		block(m, d, mid + half * along + V3{0, 0, up * high}, {thick, wide, Tau / 2 * std::max(reach, high) / Stones / 2 * 1.1f}, turn, colour, 0.03f, unit(V3{half.x / reach * up, half.y / reach * up, -along * high / reach} * -1.0f + V3{0, 0, 0.001f}));
	}
}

/** A round wall of cut stones, with openings where the caller says so. */
template <class Open>
void drum(Mesh& m, Dice& d, float from, float to, float low, float high, int around, float course, float thick, V3 colour, Open open)
{
	int c = 0;
	for (float z = from; z < to; z += course, ++c)
	{
		const float r = low + (high - low) * std::clamp((z - std::max(from, 0.0f)) / std::max(1.0f, to - std::max(from, 0.0f)), 0.0f, 1.0f);
		for (int k = 0; k < around; ++k)
		{
			const float a = Tau * (static_cast<float>(k) + (c % 2 ? 0.5f : 0.0f)) / static_cast<float>(around);
			if (open(a, z + course / 2)) { continue; }
			block(m, d, round(a, r - thick / 2, z + course / 2), {thick / 2, Tau / 2 * r / static_cast<float>(around) * 1.04f, course / 2 * 1.02f}, a, colour * d(0.88f, 1.1f), 0.03f);
		}
	}
}

/** Heavy work by people below, slender work by elves above, and half of it fallen. The light at the top is nobody's. */
void lantern(Plant& p, Dice& d)
{
	Mesh& m = p.wood;
	const V3 heavy = warm * 0.95f, pale = mix(white, warm, 0.25f) * 1.05f;
	constexpr float Waist = 27, Chamber = 64;
	auto off = [](float a, float b) { return std::remainder(a - b, Tau); };
	// A tall pointed window or door, dark within, with a frame that stands out from the wall.
	auto pointed = [&](float a, float reach, float z, float wide, float tall, float taper)
	{
		const V3 out = round(a, 1), along{-out.y, out.x, 0};
		auto at = [&](float across, float up, float proud) { return out * (reach - taper * up + proud) + along * across + V3{0, 0, z + up}; };
		const float spring = tall * 0.58f, thick = wide * 0.24f;
		const V3 dark{0.02f, 0.022f, 0.03f};
		quad(m, at(-wide, 0, 0.25f), at(wide, 0, 0.25f), at(wide, spring, 0.25f), at(-wide, spring, 0.25f), out, dark);
		for (int s = -1; s <= 1; s += 2)
		{
			const float y = static_cast<float>(s) * wide;
			quad(m, at(0, spring, 0.25f), at(y, spring, 0.25f), at(y * 0.72f, mix({spring, 0, 0}, {tall, 0, 0}, 0.55f).x, 0.25f), at(0, tall, 0.25f), out, dark);
			limb(m, at(y, -0.3f, 0.24f), at(y, spring, 0.24f), thick, thick, 5, pale); limb(m, at(y, spring, 0.24f), at(y * 0.74f, spring + (tall - spring) * 0.55f, 0.24f), thick, thick, 5, pale); limb(m, at(y * 0.74f, spring + (tall - spring) * 0.55f, 0.24f), at(0, tall + thick, 0.24f), thick, thick, 5, pale);
		}
		limb(m, at(-wide * 1.25f, -0.3f, 0.15f), at(wide * 1.25f, -0.3f, 0.15f), thick * 1.2f, thick * 1.2f, 5, pale);
	};
	constexpr float Fallen = 2.3f;
	drum(m, d, -4, Waist, 9, 7.4f, 18, 1.5f, 2.0f, heavy, [&](float a, float z)
	{
		return z > Waist - 15 * std::max(0.0f, 1 - std::fabs(off(a, Fallen)) / 0.9f);
	});
	pointed(0, 9.05f, 0, 1.9f, 7.5f, 0.06f);
	for (float a : {-0.02f, 1.05f, -1.05f, 3.14f}) { pointed(a, 8.2f, 14, 1.0f, 6, 0.06f); }
	for (int k = 0; k < 6; ++k)  // buttresses, each ending lower than the last
	{
		const float a = Tau * (static_cast<float>(k) + 0.5f) / 6, tall = k == 2 ? 7.0f : 21 - 1.4f * static_cast<float>(k);
		for (float z = -3; z < tall; z += 1.8f) { block(m, d, round(a, 10.4f - 1.7f * std::max(0.0f, z) / tall, z + 0.9f), {2.3f * (1 - 0.45f * std::max(0.0f, z) / tall), 1.25f, 0.92f}, a, heavy * 0.92f, 0.05f); }
		if (k != 2) { const V3 top = round(a, 9, tall + 0.1f); limb(m, top, top + V3{0, 0, 5.5f}, 1.0f, 0.06f, 6, pale); }
	}
	drum(m, d, Waist - 2, Chamber, 4.9f, 3.5f, 14, 1.25f, 1.1f, pale, [&](float a, float z)
	{
		// A long wound down one side.
		return z > 40 && z < 58 && std::fabs(off(a, Fallen + 0.25f * std::sin(z * 0.45f))) < 0.5f * std::sin((z - 40) / 18 * Tau / 2) + 0.1f;
	});
	for (int k = 0; k < 9; ++k) { const float a = 2.0944f * static_cast<float>(k % 3) + (k / 3 == 1 ? 1.0472f : 0.0f) + 0.2f, z = 30.0f + (k / 3 == 0 ? 0.0f : k / 3 == 1 ? 8.0f : 18.5f); if (std::fabs(off(a, Fallen)) > 0.6f) { pointed(a, 4.9f - 0.038f * (z - 27), z, 0.8f, 7, 0.038f); } }
	for (float z : {Waist + 0.2f, 45.0f, Chamber - 0.2f}) { for (int k = 0; k < 16; ++k) { const float a = Tau * static_cast<float>(k) / 16, r = z < 30 ? 6.6f : z < 50 ? 4.7f : 4.9f; if (z < 30 && std::fabs(off(a, Fallen)) < 0.8f) { continue; } block(m, d, round(a, r - 0.9f, z), {1.2f, r * 0.21f, 0.35f}, a, pale * 1.05f, 0.03f); } }
	for (int k = 0; k < 8; ++k)  // the lantern room: eight slim posts, pointed arches between them, two of them gone
	{
		const float a = Tau * static_cast<float>(k) / 8, b = a + Tau / 8, mid = a + Tau / 16;
		const bool gone = std::fabs(off(a, Fallen)) < 0.45f;
		const V3 foot = round(a, 4, Chamber), top = round(a, 4, Chamber + (gone ? d(1.5f, 3) : 7.0f));
		limb(m, foot, top, 0.36f, 0.3f, 6, pale);
		if (gone || std::fabs(off(b, Fallen)) < 0.45f) { continue; }
		const V3 tip = round(mid, 3.75f, Chamber + 10);
		limb(m, top, tip, 0.34f, 0.26f, 5, pale, {0, 0, -0.4f}); limb(m, round(b, 4, Chamber + 7), tip, 0.34f, 0.26f, 5, pale, {0, 0, -0.4f});
		limb(m, tip, round(mid, 1.2f, Chamber + 17), 0.26f, 0.16f, 5, pale); limb(m, top, top + V3{0, 0, 5}, 0.32f, 0.03f, 5, pale);
	}
	limb(m, {0, 0, Chamber + 16.5f}, {0.5f, 0.2f, Chamber + 27}, 1.25f, 0.05f, 8, pale * 0.95f);
	blob(p.glow, d, {0, 0, Chamber + 4.6f}, {1.5f, 1.5f, 2.1f}, 7, 10, {1.0f, 0.62f, 0.24f}, 0.05f);
	for (int k = 0; k < 30; ++k)  // what is left of the walls round it
	{
		const float a = Tau * static_cast<float>(k) / 30, high = 5.5f * std::max(0.0f, 0.35f + 0.8f * std::sin(a * 2 + 1) + d(-0.15f, 0.15f));
		if (std::fabs(off(a, 0)) < 0.2f) { continue; }
		for (float z = -3; z < high; z += 1.5f) { block(m, d, round(a, 23, z), {0.9f, 2.5f, 0.77f}, a, heavy * 0.9f); }
	}
	for (int k = 0; k < 46; ++k) { const float s = d(0.35f, 1.5f); block(m, d, round(Fallen + d(-0.8f, 0.8f), d(10, 25), s * 0.3f), {s, s * d(0.7f, 1.3f), s * 0.7f}, d(0, Tau), k % 3 ? heavy : pale, 0.12f, unit(any(d) + V3{0, 0, 1.2f})); }
}
}  // namespace

int sightShape(Sight kind, int look, bool ruined)
{
	const int way = kind == Sight::Bones || kind == Sight::Giant ? look % 3 : (look >> 1) % 2;
	return static_cast<int>(kind) * 6 + way * 2 + (ruined ? 1 : 0);
}

Plant sight(Sight kind, int look, bool ruined)
{
	Plant p;
	Mesh& m = p.wood;
	Dice d(static_cast<uint32_t>(sightShape(kind, look, ruined)) + 401u);
	const bool alike = (look >> 1) % 2 == 0;
	switch (kind)
	{
	case Sight::Ruin:  // a street of roofless houses
		for (int i = 0; i < 9; ++i)
		{
			const V3 at{static_cast<float>(i / 2) * 15 - 30 + d(-2, 2), (i % 2 ? 1.0f : -1.0f) * d(9, 12), 0};
			const float w = d(3.6f, 5), h = d(3, 4), high = d(2.6f, 3.8f), whole = d(0.25f, 0.65f), t = d(-0.15f, 0.15f);
			auto corner = [&](float x, float y) { return at + V3{x * w * std::cos(t) - y * h * std::sin(t), x * w * std::sin(t) + y * h * std::cos(t), 0}; };
			wall(m, d, corner(-1, -1), corner(1, -1), high, 0.55f, warm, whole); wall(m, d, corner(1, -1), corner(1, 1), high * 1.3f, 0.55f, warm, whole);
			wall(m, d, corner(1, 1), corner(-1, 1), high, 0.55f, warm, whole); wall(m, d, corner(-1, 1), corner(-1, -1), high * 1.3f, 0.55f, warm, whole * 0.8f);
			for (int k = 0; k < 3; ++k) { const V3 b = corner(d(-0.8f, 0.8f), d(-0.8f, 0.8f)); limb(m, b + V3{0, 0, 0.1f}, b + round(d(0, Tau), 2.4f, d(0.3f, 2)), 0.13f, 0.11f, 4, timber); }
			if (i == 3) { for (float z = -1; z < 8.4f; z += 0.7f) { block(m, d, corner(1, 0) + V3{0, 0, z}, {0.75f, 0.95f, 0.36f}, t, stone); } }
			if (!alike && i % 2) { const Plant birch = tree(Tree::Birch, i % Shapes, false); for (int part = 0; part < 2; ++part) { Mesh q = part ? birch.leaf : birch.wood; for (V3& v : q.at) { v = v * 0.75f + at; } join(part ? p.leaf : m, q); } }
		}
		break;
	case Sight::Spears:  // a long green mound
	{
		const std::vector<Lump> l{{{-24, 0, -3}, {24, 0, -3}, 8, 8, 1.5f, 1}};
		Mesh mound = figure::sculpt(l, 1.6f, 1);
		for (V3& c : mound.colour) { c = turf * d(0.85f, 1.15f); }
		join(m, mound);
		for (int i = 0; i < (alike ? 210 : 13); ++i)
		{
			const float x = alike ? d(-29, 29) : -27 + 4.5f * static_cast<float>(i), y = alike ? d(-10, 10) : d(-0.6f, 0.6f), side = std::max(0.0f, 1 - y * y / 144) * (std::fabs(x) < 24 ? 1.0f : std::max(0.0f, 1 - (std::fabs(x) - 24) * (std::fabs(x) - 24) / 64));
			const V3 foot{x, y, std::sqrt(side) * 8 - 3.6f}, top = foot + (alike ? V3{d(-0.4f, 0.4f), d(-0.4f, 0.4f), d(2.6f, 3.8f)} : V3{d(1, 2.4f), d(-0.5f, 0.5f), d(7, 11)});
			limb(m, foot, top, alike ? 0.05f : 0.13f, alike ? 0.04f : 0.09f, 4, timber);
			if (alike) { limb(m, top, mix(foot, top, 1.2f), 0.1f, 0.005f, 4, rust * 1.6f); }
			else { limb(m, mix(foot, top, 0.93f) + V3{0, -1.3f, 0}, mix(foot, top, 0.93f) + V3{0, 1.3f, 0}, 0.07f, 0.06f, 4, timber); const V3 hang = mix(foot, top, 0.93f); quad(p.wood, hang + V3{0, -1.1f, 0}, hang + V3{0, d(-0.6f, 0.4f), 0}, hang + V3{0.5f, d(-0.9f, 0), -d(1.4f, 3.4f)}, hang + V3{0.3f, -1.2f, -d(1, 2.4f)}, {1, 0, 0.2f}, rust); }
		}
		break;
	}
	case Sight::Bones:
		if (look % 3 == 0) { ribs(p, d); }
		else if (look % 3 == 1)  // a skull with its mouth open
		{
			std::vector<Lump> l{{{-6, 0, 9}, {3, 0, 9}, 8, 7, 1, 0.95f, bone}, {{3, 0, 9.5f}, {15, 0, 8.6f}, 6, 3.6f, 1.1f, 0.75f, bone}, {{-5, 0, 0.5f}, {14, 0, -0.6f}, 4.4f, 2.8f, 1.4f, 0.55f, bone * 0.9f}, {{3, 0, 4.6f}, {17, 0, 3.7f}, 4, 2.2f, 1.1f, 0.7f, {0.05f, 0.04f, 0.03f}, true}};
			for (int s = -1; s <= 1; s += 2)
			{
				const float y = static_cast<float>(s);
				l.push_back({{12, y * 3, 5}, {20, y * 5.5f, 6}, 1.1f, 0.8f, 1, 1, bone * 1.15f}); l.push_back({{20, y * 5.5f, 6}, {25, y * 4.6f, 13}, 0.8f, 0.18f, 1, 1, bone * 1.15f});
				l.push_back({{6.5f, y * 5.8f, 11.5f}, {7, y * 7, 11.8f}, 2, 1.7f, 1, 1, {0.05f, 0.04f, 0.03f}, true});
				l.push_back({{-9, y * 5, 14}, {-15, y * 9, 20}, 1.5f, 0.3f, 1, 1, bone * 0.8f});
				for (int t = 0; t < 6; ++t) { const float x = 5 + 1.8f * static_cast<float>(t); l.push_back({{x, y * (4.4f - 0.35f * static_cast<float>(t)), 5.6f}, {x, y * (4.3f - 0.35f * static_cast<float>(t)), 3.8f}, 0.55f, 0.12f, 1, 1, bone * 1.2f}); }
			}
			m = figure::sculpt(l, 0.42f, 0.9f);
		}
		else  // poles, with a wolf's skull on the tallest
		{
			for (int i = 0; i < 11; ++i) { const float a = Tau * static_cast<float>(i) / 11, tall = i ? d(8, 11) : 16.5f; const V3 foot = round(a, 9, -1), top = foot + V3{d(-0.6f, 0.6f), d(-0.6f, 0.6f), tall}; limb(m, foot, top, 0.24f, 0.14f, 5, timber); if (i) { continue; }
				Mesh head = figure::sculpt({{{0, 0, 0}, {1.1f, 0, 0.1f}, 1.15f, 0.9f, 1, 0.9f, bone}, {{1.1f, 0, -0.1f}, {3.1f, 0, -0.4f}, 0.7f, 0.42f, 1, 0.8f, bone}, {{0.95f, -0.8f, 0.4f}, {1.2f, -1.1f, 0.4f}, 0.36f, 0.3f, 1, 1, {}, true}, {{0.95f, 0.8f, 0.4f}, {1.2f, 1.1f, 0.4f}, 0.36f, 0.3f, 1, 1, {}, true}}, 0.12f, 0.2f);
				for (V3& v : head.at) { v = v + top; } join(m, head);
				quad(m, top + V3{-0.3f, -0.9f, -0.5f}, top + V3{-0.3f, 0.9f, -0.5f}, top + V3{-1.6f, 0.6f, -5}, top + V3{-1.2f, -0.7f, -6.2f}, {-1, 0, 0.2f}, {0.2f, 0.19f, 0.18f}); }
		}
		break;
	case Sight::Rest:  // a small white house by itself
		block(m, d, {0, 0, 1.6f}, {4.2f, 3, 3.2f}, 0, white * 1.15f, 0.01f);
		quad(m, {-4.6f, -3.5f, 4.5f}, {4.6f, -3.5f, 4.5f}, {4.6f, 0, 7.6f}, {-4.6f, 0, 7.6f}, unit({0, -1, 1.1f}), {0.28f, 0.1f, 0.06f}); quad(m, {-4.6f, 3.5f, 4.5f}, {4.6f, 3.5f, 4.5f}, {4.6f, 0, 7.6f}, {-4.6f, 0, 7.6f}, unit({0, 1, 1.1f}), {0.28f, 0.1f, 0.06f});
		for (int s = -1; s <= 1; s += 2) { const float x = static_cast<float>(s) * 4.15f; const int32_t a = put(m, {x, -3, 4.7f}, {static_cast<float>(s), 0, 0}, white), b = put(m, {x, 3, 4.7f}, {static_cast<float>(s), 0, 0}, white), c = put(m, {x, 0, 7.4f}, {static_cast<float>(s), 0, 0}, white); face(m, a, b, c); }
		block(m, d, {4.22f, 0, 1.2f}, {0.06f, 0.65f, 1.2f}, 0, timber, 0.01f);
		for (int s = -1; s <= 1; s += 2) { block(m, d, {0.6f, static_cast<float>(s) * 3.02f, 2.4f}, {0.5f, 0.06f, 0.6f}, 0, {1.4f, 0.8f, 0.25f}, 0.01f); }
		tower(m, d, {-3, 0, 5}, 0.9f, 0.8f, 5, white); spire(m, {-3, 0, 10}, 1.2f, 3, {0.28f, 0.1f, 0.06f});
		if (!alike) { const Plant pine = tree(Tree::Pine, 1, false); for (int part = 0; part < 2; ++part) { Mesh q = part ? pine.leaf : pine.wood; for (V3& v : q.at) { v = V3{v.x + v.z * 0.35f, v.y, v.z} * 1.4f + V3{-10, 4, 0}; } join(part ? p.leaf : m, q); } }
		break;
	case Sight::Watch:
		keep(p, d);
		if (!alike) { const Plant oak = tree(Tree::Oak, 0, false); for (int part = 0; part < 2; ++part) { Mesh q = part ? oak.leaf : oak.wood; for (V3& v : q.at) { v = v * 1.5f + V3{0, 0, 24}; } join(part ? p.leaf : m, q); } block(m, d, {0, 0, 24}, {6, 6, 0.8f}, 0, slate); }
		break;
	case Sight::Horn:  // a peak that leans, or is split at the top
	{
		std::vector<Lump> l;
		if (alike) { l = {{{0, 0, -10}, {5, 0, 42}, 34, 17, 1, 1}, {{5, 0, 42}, {24, 0, 82}, 17, 8.5f, 1, 1}, {{24, 0, 82}, {42, 0, 104}, 8.5f, 2.6f, 1, 1}, {{-20, 14, -10}, {-14, 8, 26}, 20, 7, 1, 1}, {{12, -20, -10}, {10, -14, 32}, 18, 6, 1, 1}}; }
		else { l = {{{0, 0, -10}, {0, 0, 48}, 36, 20, 1, 1}, {{-6, 0, 48}, {-13, 0, 112}, 14, 3.4f, 0.8f, 1}, {{8, 0, 46}, {14, 0, 96}, 12.5f, 3, 0.8f, 1}, {{16, 18, -10}, {10, 12, 34}, 18, 6, 1, 1}, {{-20, -16, -10}, {-14, -10, 30}, 19, 6, 1, 1}}; }
		rock(m, l, 2.2f, 5, 1.7f, {0.27f, 0.26f, 0.27f});
		for (size_t i = 0; i < m.at.size(); ++i) { const float snow = std::clamp((m.at[i].z - 62) / 14, 0.0f, 1.0f) * std::clamp((m.out[i].z - 0.12f) * 4, 0.0f, 1.0f); m.colour[i] = mix(m.colour[i], {0.8f, 0.83f, 0.88f}, snow); }
		break;
	}
	case Sight::Needles:
		if (alike) { columns(p, d); }
		else for (int i = 0; i < 9; ++i)  // a row of blades, edge on
		{
			const float x = (static_cast<float>(i) - 4) * 7.5f, tall = d(24, 46) * (1 - 0.07f * std::fabs(static_cast<float>(i) - 4)), lean = d(-2, 2);
			rock(m, {{{x, 0, -5}, {x + lean * 0.5f, 0, tall * 0.6f}, 7.5f, 5, 0.24f, 1}, {{x + lean * 0.5f, 0, tall * 0.6f}, {x + lean, 0, tall}, 5, 0.9f, 0.24f, 1}}, 0.9f, 1, 0.35f, {0.3f, 0.29f, 0.3f});
		}
		break;
	case Sight::Arch:
		arch(p, alike ? 17.0f : 19.0f, alike ? 24.0f : 28.0f, !alike);
		if (!alike) { arch(p, 8, 10, true); }
		break;
	case Sight::Falls:  // the cliff is behind, and the pool in front
	{
		std::vector<Lump> l;
		for (int i = 0; i < 9; ++i) { const float a = Tau * (0.25f + 0.5f * static_cast<float>(i) / 8), r = 25; l.push_back({round(a, r, -6), round(a, r + 1, 24 + 5 * std::sin(static_cast<float>(i) * 1.9f)), 9.5f, 8, 1, 1}); }
		l.push_back({{-34, 0, -6}, {-34, 0, 22}, 16, 14, 1, 1});
		rock(m, l, 1.6f, 4, 1.0f, alike ? V3{0.25f, 0.24f, 0.24f} : V3{0.12f, 0.2f, 0.16f});
		const int threads = alike ? 26 : 34;
		for (int i = 0; i < threads; ++i)
		{
			// Alike: one body of water, a few strands deep. Otherwise about a dozen threads, each of two or three strands.
			const float along = alike ? d(-1, 1) : (static_cast<float>(i % 12) - 5.5f) / 5.5f + d(-0.03f, 0.03f), a = Tau / 2 + (alike ? 0.2f : 0.5f) * along, fall = d(0.86f, 1.0f), near = d(-0.5f, 0.5f) - (alike ? 1.0f - std::fabs(along) : 0.0f);
			const V3 side = round(a + Tau / 4, alike ? d(0.4f, 1.1f) : d(0.14f, 0.4f));
			V3 last = round(a, 21, 27.2f);
			const float shade = d(0.72f, 1.0f);
			for (int k = 0; k <= 8; ++k)
			{
				const float f = static_cast<float>(k) / 8, thin = 1 - 0.25f * f + (k == 8 ? 0.6f : 0.0f);
				const V3 next = round(a, 15.0f - 4.6f * std::sqrt(f) + near, 27.0f * (1 - f * fall));
				quad(m, last - side, last + side, next + side * thin, next - side * thin, unit(round(a, -1, 0.4f)), mix(V3{0.42f, 0.6f, 0.66f}, V3{0.85f, 0.93f, 0.97f}, 0.25f + 0.75f * f) * shade);
				last = next;
			}
		}
		for (int i = 0; i < 26; ++i) { const float a = Tau / 2 + d(-0.62f, 0.62f), s = d(0.5f, 1.5f); blob(m, d, round(a, d(8.8f, 11.5f), 0.3f), {s, s, s * 0.7f}, 4, 6, {0.8f, 0.88f, 0.92f}); }
		plate(m, {0, 0, 0.3f}, 16.5f, {0.05f, 0.13f, 0.14f}, {0.12f, 0.24f, 0.26f});
		for (int i = 0; i < 16; ++i) { const float a = d(-1.4f, 1.4f), s = d(0.6f, 2.2f); block(m, d, round(a, d(15, 21), s * 0.2f), {s, s * 0.8f, s * 0.6f}, d(0, Tau), stone, 0.2f); }
		break;
	}
	case Sight::Elder:
		elder(p, d);
		for (Mesh* half : {&p.wood, &p.leaf}) { for (V3& v : half->at) { v = alike ? V3{v.x, v.y, v.z * 1.45f} : V3{v.x * 1.45f, v.y * 1.45f, v.z * 0.95f}; } }
		break;
	case Sight::Table: break;  // the land itself does this one
	case Sight::Stack:  // out in the sea. The water is at zero
		rock(m, alike ? std::vector<Lump>{{{0, 0, -18}, {1, 0, 26}, 11, 8.5f, 1, 1}, {{1, 0, 26}, {2, 1, 46}, 8.5f, 6.5f, 1, 1}, {{14, 6, -18}, {13, 5, 9}, 6, 4, 1, 1}} : std::vector<Lump>{{{0, 0, -18}, {0, 0, 34}, 13, 11, 1, 1}, {{0, 0, 34}, {0, 0, 38}, 11, 11, 1, 0.8f}, {{-17, 5, -18}, {-16, 4, 13}, 5, 3, 1, 1}}, 1.3f, 2.5f, 1.0f, alike ? V3{0.36f, 0.35f, 0.33f} : V3{0.12f, 0.12f, 0.135f});
		if (alike) { for (size_t i = 0; i < m.at.size(); ++i) { if (m.out[i].z > 0.35f && m.at[i].z > 12) { m.colour[i] = white * 1.2f; } } }
		break;
	case Sight::SkyStone:
		rock(m, {{{0, 0, -3}, {2, 0, 7}, 10, 8, 1.15f, 0.9f}, {{-4, 3, 0}, {4, -2, 9}, 7, 6, 1, 1}}, 0.9f, 2, 0.45f, {0.035f, 0.035f, 0.045f});
		for (V3& c : m.colour) { c = {0.022f, 0.022f, 0.03f}; }
		if (!alike) { for (int k = 0; k < 5; ++k) { block(m, d, {3 + 1.3f * static_cast<float>(k), -8.4f + 0.5f * static_cast<float>(k), 3 + 2 * static_cast<float>(k)}, {0.5f, 1.4f, 1.3f}, 0.4f, {0.3f, 1.5f, 2.4f}, 0.2f, unit({0.4f, 0, 1})); } }
		break;
	case Sight::StoneWood:  // agate trunks, standing or fallen
		for (int i = 0; i < 95; ++i)
		{
			const V3 at = round(d(0, Tau), 42 * std::sqrt(d()));
			const float tall = d(5, 13), wide = d(0.35f, 0.8f), lean = d(-0.6f, 0.6f);
			const V3 way = alike ? V3{lean, d(-0.6f, 0.6f), tall} : round(0.4f + d(-0.09f, 0.09f), tall, d(-0.2f, 0.4f)), foot = at + V3{0, 0, alike ? -1.0f : wide * 0.6f};
			const int pieces = 4;
			for (int k = 0; k < pieces; ++k) { limb(m, foot + way * (static_cast<float>(k) / pieces), foot + way * (static_cast<float>(k + 1) / pieces), wide * (1 - 0.14f * static_cast<float>(k)), wide * (1 - 0.14f * static_cast<float>(k + 1)), 7, k % 2 ? V3{0.42f, 0.13f, 0.07f} : V3{0.4f, 0.27f, 0.2f}); }
			if (alike) { for (int k = 0; k < 3; ++k) { const V3 from = foot + way * d(0.5f, 0.95f); limb(m, from, from + round(d(0, Tau), d(1, 2.6f), d(0.5f, 1.8f)), 0.16f, 0.05f, 4, {0.36f, 0.14f, 0.08f}); } }
		}
		break;
	case Sight::Terraces:  // pools on steps, or lying side by side
	{
		const V3 hues[] = {{0.05f, 0.34f, 0.4f}, {0.08f, 0.36f, 0.2f}, {0.5f, 0.36f, 0.06f}, {0.04f, 0.2f, 0.45f}};
		for (int i = 0; i < 17; ++i)
		{
			const int row = i % 5;
			const float up = alike ? 2.3f * static_cast<float>(row) : 0.2f, r = alike ? d(5, 7) : d(3.5f, 7);
			const V3 at = alike ? V3{-18 + 9 * static_cast<float>(row), (static_cast<float>(i / 5) - 1.5f) * 10.5f + d(-1.5f, 1.5f), 0} : round(static_cast<float>(i) * 2.4f, 7.2f * std::sqrt(static_cast<float>(i)));
			for (int k = 0; k < 18; ++k)  // a rim of old salt, white above and orange below
			{
				const float a = Tau * static_cast<float>(k) / 18, b = Tau * static_cast<float>(k + 1) / 18;
				const V3 out = round((a + b) / 2, 1), i1 = at + round(a, r - 0.6f, up + 0.45f), i2 = at + round(b, r - 0.6f, up + 0.45f), o1 = at + round(a, r, up + 0.45f), o2 = at + round(b, r, up + 0.45f), f1 = at + round(a, r + 0.9f, -1.5f), f2 = at + round(b, r + 0.9f, -1.5f);
				quad(m, i1, i2, o2, o1, {0, 0, 1}, white * 1.2f); quad(m, o1, o2, f2, f1, out, k % 3 ? V3{0.62f, 0.4f, 0.2f} : V3{0.7f, 0.62f, 0.52f});
			}
			plate(m, at + V3{0, 0, up + 0.3f}, r - 0.55f, hues[(i + row) % 4] * 1.5f + V3{0.15f, 0.12f, 0.02f}, hues[(i + row) % 4]);
		}
		break;
	}
	case Sight::Ring:
		if (alike) { ring(p, d); break; }
		for (int i = 0; i < 22; ++i) { const float tall = d(5, 7.5f); block(m, d, {(static_cast<float>(i / 2) - 5) * 6.5f, i % 2 ? 4.5f : -4.5f, tall / 2 - 1.5f}, {0.8f, 1.25f, tall / 2 + 1.5f}, 0, warm, 0.14f, unit({d(-0.07f, 0.07f), d(-0.07f, 0.07f), 1})); }
		break;
	case Sight::Stair:
	{
		const int steps = alike ? 46 : 40;
		for (int i = 0; i < steps; ++i)
		{
			const float up = 0.42f * static_cast<float>(i);
			const bool turned = alike && i >= 26;
			const V3 at = turned ? V3{26 * 0.62f, static_cast<float>(i - 26) * 0.62f + 1.6f, 0} : V3{static_cast<float>(i) * 0.62f, 0, 0};
			const float deep = !alike || i < 26 ? up / 2 + 1.2f : 0.9f;  // past the turn there is nothing beneath
			block(m, d, {at.x, at.y, up - deep}, {turned ? 1.7f : 0.34f, turned ? 0.34f : 1.7f, deep}, 0, white * 0.8f, 0.03f);
		}
		if (!alike) { const float x = 25.4f, z = 16.6f; block(m, d, {x + 0.6f, 0, z / 2 - 0.7f}, {1.6f, 2.4f, z / 2 + 0.8f}, 0, white * 0.75f, 0.02f); for (int s = -1; s <= 1; s += 2) { block(m, d, {x + 0.6f, static_cast<float>(s) * 1.7f, z + 2.4f}, {0.5f, 0.45f, 2.6f}, 0, white * 0.8f, 0.02f); } block(m, d, {x + 0.6f, 0, z + 5.4f}, {0.6f, 2.6f, 0.45f}, 0, white * 0.8f, 0.02f); }
		break;
	}
	case Sight::Giant:
	{
		using figure::Bit; using figure::Joint;
		if (look % 3 == 0)  // an open hand
		{
			std::vector<Lump> l{{{0, 0, -5}, {0, 0, 5}, 3.2f, 3.6f, 1, 1}, {{0, -2.4f, 8}, {0, 2.4f, 8}, 3.4f, 3.4f, 1, 1.2f}};
			for (int k = 0; k < 4; ++k) { const float y = -4.2f + 2.8f * static_cast<float>(k), len = k == 0 ? 0.8f : k == 2 ? 1.1f : 1; l.push_back({{0, y, 10.5f}, {1.2f, y * 1.15f, 10.5f + 5 * len}, 1.4f, 1.25f, 1, 1}); l.push_back({{1.2f, y * 1.15f, 10.5f + 5 * len}, {3.4f, y * 1.2f, 10.5f + 9 * len}, 1.25f, 0.85f, 1, 1}); }
			l.push_back({{0.5f, 4.4f, 6}, {3, 7.6f, 9.5f}, 1.7f, 1.4f, 1, 1}); l.push_back({{3, 7.6f, 9.5f}, {4.6f, 8.4f, 13}, 1.4f, 0.9f, 1, 1});
			rock(m, l, 0.55f, 0.9f, 0.18f, stone * 1.7f);
		}
		else if (look % 3 == 1) { Joint j = Joint::make({0, 0, 12}, 0, 82, 0); carve(m, Bit::Head, j, 42, stone * 1.7f); }  // a face, on its side
		else  // knees and a shoulder
		{
			for (int s = -1; s <= 1; s += 2) { const float y = static_cast<float>(s) * 6; rock(m, {{{9, y, -6}, {4, y, 12}, 4, 3.6f, 1, 1}, {{4, y, 12}, {-9, y, -6}, 3.8f, 4.6f, 1, 1}}, 0.7f, 1.2f, 0.2f, stone * 1.7f); }
			rock(m, {{{-22, -9, -5}, {-22, -6, 3}, 6, 5, 1, 1}, {{-22, -6, 3}, {-20, 6, -4}, 5, 6, 1, 1}}, 0.8f, 1.5f, 0.25f, stone * 1.7f);
		}
		break;
	}
	case Sight::Colossus:
	{
		using figure::Bit; using figure::Pose;
		Pose stand;
		stand.v[Pose::ShoulderL] = 6; stand.v[Pose::ElbowL] = 24; stand.v[Pose::OutL] = 9; stand.v[Pose::ShoulderR] = 78; stand.v[Pose::ElbowR] = 12; stand.v[Pose::OutR] = 14; stand.v[Pose::SplayL] = stand.v[Pose::SplayR] = 5; stand.v[Pose::HipR] = 8; stand.v[Pose::KneeR] = 6; stand.v[Pose::Nod] = 8;
		const figure::Body b = figure::assemble(stand, 0);
		constexpr float Times = 20;  // a person of 34 metres
		const V3 grey = stone * 1.5f;
		Mesh body;
		for (int s = 0; s < 2; ++s) { carve(body, Bit::Thigh, b.thigh[s], Times, grey); carve(body, Bit::Shin, b.shin[s], Times, grey); carve(body, Bit::Shoe, b.shoe[s], Times, grey); }
		if (!ruined)
		{
			carve(body, Bit::Torso, b.torso, Times, grey); carve(body, Bit::Hem, b.hips, Times, grey); carve(body, Bit::Head, b.head, Times, grey); carve(body, Bit::Hair, b.head, Times, grey * 0.85f);
			if (alike) { carve(body, Bit::Beard, b.head, Times, grey * 0.85f); }
			for (int s = 0; s < 2; ++s) { carve(body, Bit::UpperArm, b.upperArm[s], Times, grey); carve(body, Bit::Forearm, b.forearm[s], Times, grey); carve(body, Bit::Hand, b.hand[s], Times, grey); }
		}
		else
		{
			carve(body, Bit::Head, figure::Joint::make({-95, 40, 8}, 0, 70, 30), Times, grey); carve(body, Bit::Torso, figure::Joint::make({-90, -45, 0}, 80, 0, 20), Times, grey); carve(body, Bit::Forearm, figure::Joint::make({30, 70, 0}, 85, 0, 50), Times, grey);
			for (int i = 0; i < 26; ++i) { const float s = d(0.4f, 1.7f); block(m, d, round(d(0, Tau), d(8, 26), s * 0.2f - 2), {s, s, s * 0.7f}, d(0, Tau), grey, 0.2f); }
		}
		for (V3& v : body.at) { v.z += 2; }
		for (size_t i = 0; i < body.at.size(); ++i) { body.colour[i] = mix(body.colour[i], turf, std::clamp((body.out[i].z - 0.75f) * 2, 0.0f, 0.4f)); }
		join(m, body);
		block(m, d, {0, 0, -0.6f}, {7.5f, 7.5f, 2.6f}, 0, stone, 0.02f);
		break;
	}
	case Sight::Beacon:
		tower(m, d, {}, 3.6f, 2.2f, 38, white * 0.7f, ruined ? 14.0f : 1e9f);
		block(m, d, {0, 0, 38.4f}, {3.2f, 3.2f, 0.5f}, 0, stone, 0.02f);
		for (int k = 0; k < 8; ++k) { const float a = Tau * static_cast<float>(k) / 8; limb(m, round(a, 0.8f, 39), round(a, 2, 42.4f), 0.12f, 0.12f, 4, iron); limb(m, round(a, 2, 42.4f), round(a + Tau / 8, 2, 42.4f), 0.12f, 0.12f, 4, iron); }
		if (!ruined) { cloud(m, d, {0, 0, 42.6f}, {1.7f, 1.7f, 2.2f}, 60, 1.2f, {9, 3.2f, 0.7f}); }
		break;
	case Sight::Bell:
		tower(m, d, {}, 2.8f, 2.4f, 17, warm, ruined ? 11.0f : 1e9f);
		for (int k = 0; k < 4; ++k) { if (ruined && k == 1) { continue; } block(m, d, round(Tau * (static_cast<float>(k) + 0.5f) / 4, 3, 19.5f), {0.45f, 0.45f, 2.8f}, 0, warm, 0.03f); }
		if (!ruined) { spire(m, {0, 0, 22.2f}, 3.1f, 6.5f, {0.2f, 0.1f, 0.07f}); limb(m, {0, 0, 21.9f}, {0, 0, 21}, 0.1f, 0.1f, 4, iron); limb(m, {0, 0, 21.2f}, {0, 0, 18.8f}, 0.45f, 1.15f, 10, {0.32f, 0.2f, 0.06f}); }
		break;
	case Sight::Span:  // the river runs under the middle
	{
		constexpr int Arches = 5;
		constexpr float Wide = 21, High = 15;
		for (int i = 0; i <= Arches; ++i)
		{
			const float x = (static_cast<float>(i) - Arches / 2.0f) * Wide;
			for (float z = -14; z < High - 6; z += 2.4f) { block(m, d, {x, 0, z + 1.2f}, {2.3f, 3.4f, 1.24f}, 0, white * 0.85f, 0.03f); }
			if (i == Arches || (ruined && i == Arches / 2)) { continue; }
			bow(m, d, {x + 1.5f, 0, High - 6}, {x + Wide - 1.5f, 0, High - 6}, 7, 1.0f, 3.1f, white * 0.85f);
			for (int k = 0; k < 7; ++k) { block(m, d, {x + Wide * (static_cast<float>(k) + 0.5f) / 7, 0, High + 2.5f}, {Wide / 14 * 1.02f, 3.5f, 0.8f}, 0, white * 0.8f, 0.03f); for (int s = -1; s <= 1; s += 2) { block(m, d, {x + Wide * (static_cast<float>(k) + 0.5f) / 7, static_cast<float>(s) * 3.2f, High + 3.9f}, {Wide / 14, 0.3f, 0.6f}, 0, white * 0.8f, 0.04f); } }
			for (int s = 0; s < 2; ++s) { block(m, d, {x + (s ? Wide - 3 : 3.0f), 0, High - 1}, {2.6f, 3, 3}, 0, white * 0.8f, 0.03f); }
		}
		break;
	}
	case Sight::Tomb:
		for (int s = 0; s < 7; ++s)
		{
			const float w = 21 - 2.7f * static_cast<float>(s), z = 2.3f * static_cast<float>(s);
			for (int side = 0; side < 4; ++side)
			{
				const float turn = Tau / 4 * static_cast<float>(side);
				const int stones = std::max(3, 9 - s);
				for (int k = 0; k < stones; ++k)
				{
					const float off = ((static_cast<float>(k) + 0.5f) / static_cast<float>(stones) * 2 - 1) * w;
					if (s < 2 && side == 0 && std::fabs(off) < 2.4f) { continue; }
					if (ruined && side < 2 && off * (side ? -1.0f : 1.0f) > w * (0.9f - 0.13f * static_cast<float>(s)) + d(-1, 1)) { continue; }
					block(m, d, round(turn, w - 1.5f, z + (s ? 0.0f : -1.0f)) + round(turn + Tau / 4, off), {1.7f, w / static_cast<float>(stones) * 1.02f, s ? 1.2f : 2.2f}, turn, warm * 0.9f, 0.04f);
				}
			}
			block(m, d, {0, 0, z + 0.6f}, {w - 1.8f, w - 1.8f, 0.55f}, 0, warm * 0.6f, 0.005f);
			if (ruined && s && s % 2 == 0) { const Plant fir = tree(s == 4 ? Tree::Birch : Tree::Oak, s % Shapes, false); for (int part = 0; part < 2; ++part) { Mesh q = part ? fir.leaf : fir.wood; for (V3& v : q.at) { v = v * 0.7f + round(static_cast<float>(s) * 1.3f, w - 0.5f, z + 1.2f); } join(part ? p.leaf : m, q); } }
		}
		block(m, d, {17.6f, 0, 1.6f}, {0.3f, 2.5f, 3}, 0, {0.02f, 0.02f, 0.025f}, 0.01f);
		break;
	case Sight::Lantern: lantern(p, d); break;
	default:  // a wind harp
	{
		for (int s = -1; s <= 1; s += 2) { const float y = static_cast<float>(s) * 5; limb(m, {0, y * 1.25f, -1.5f}, {0, y, 22}, 0.55f, 0.35f, 6, iron); limb(m, {5, y * 1.2f, -1}, {0, y * 1.05f, 12}, 0.32f, 0.22f, 5, iron); limb(m, {-5, y * 1.2f, -1}, {0, y * 1.05f, 12}, 0.32f, 0.22f, 5, iron); }
		limb(m, {0, -6, 21.4f}, {0, 6, 21.4f}, 0.42f, 0.42f, 6, iron, {0, 0, 0.8f}); limb(m, {0, -6, 2.4f}, {0, 6, 2.4f}, 0.42f, 0.42f, 6, iron);
		for (int i = 0; i < 17; ++i) { if (ruined && i % 5) { continue; } const float y = (static_cast<float>(i) - 8) * 0.56f; limb(m, {0, y, 2.4f}, {0, y, 21.8f}, 0.035f, 0.035f, 3, {0.5f, 0.45f, 0.35f}); }
		break;
	}
	}
	return p;
}
}  // namespace hz::plants
