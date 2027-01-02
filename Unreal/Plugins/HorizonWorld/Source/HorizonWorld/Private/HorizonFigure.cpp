#include "HorizonFigure.h"

#include "HorizonClay.h"

#include <algorithm>
#include <cmath>

namespace hz::figure
{
namespace
{
constexpr float Deg = 0.01745329252f, Pi = 3.14159265f;
float mix(float a, float b, float t) { return a + (b - a) * t; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 v) { const float l = std::sqrt(dot(v, v)); return l > 1e-6f ? v * (1 / l) : V3{0, 0, 1}; }
float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
float wave(float turns) { return std::sin(turns * 2 * Pi); }
/** Slow wandering between -1 and 1. */
float drift(float t, float seed) { return (std::sin(t * 0.37f + seed * 7.1f) + std::sin(t * 0.83f + seed * 3.3f) * 0.6f + std::sin(t * 0.19f + seed) * 0.8f) / 2.4f; }

float away(const Lump& l, V3 p)
{
	// Squeezing the space around the rod squeezes the rod.
	const V3 s{1, 1 / l.wide, 1 / l.tall};
	auto squeeze = [&](V3 v) { return V3{v.x * s.x, v.y * s.y, v.z * s.z}; };
	const V3 mid = (l.a + l.b) * 0.5f, a = squeeze(l.a - mid), b = squeeze(l.b - mid), q = squeeze(p - mid), ab = b - a;
	const float len = dot(ab, ab), t = len > 1e-6f ? clamp01(dot(q - a, ab) / len) : 0;
	const V3 d = q - a - ab * t;
	return (std::sqrt(dot(d, d)) - mix(l.ra, l.rb, t)) * std::min({1.0f, l.wide, l.tall});
}
}  // namespace

Joint Joint::make(V3 at, float swing, float lean, float twist)
{
	const float cs = std::cos(swing * Deg), ss = std::sin(swing * Deg), cl = std::cos(lean * Deg), sl = std::sin(lean * Deg), ct = std::cos(twist * Deg), st = std::sin(twist * Deg);
	const Joint a{{cs, 0, ss}, {0, 1, 0}, {-ss, 0, cs}, {}}, b{{1, 0, 0}, {0, cl, sl}, {0, -sl, cl}, {}}, c{{ct, st, 0}, {-st, ct, 0}, {0, 0, 1}, {}};
	Joint out = c * (b * a);
	out.at = at;
	return out;
}

Mesh sculpt(const std::vector<Lump>& lumps, float cell, float blend)
{
	V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	for (const Lump& l : lumps)
	{
		if (l.cut) { continue; }
		const float r = std::max(l.ra, l.rb) + blend + cell;
		for (V3 p : {l.a, l.b})
		{
			lo = {std::min(lo.x, p.x - r), std::min(lo.y, p.y - r * l.wide), std::min(lo.z, p.z - r * l.tall)};
			hi = {std::max(hi.x, p.x + r), std::max(hi.y, p.y + r * l.wide), std::max(hi.z, p.z + r * l.tall)};
		}
	}
	auto field = [&](V3 p)
	{
		float d = 1e9f;
		for (const Lump& l : lumps)
		{
			if (l.cut) { continue; }
			const float e = away(l, p), h = std::max(blend - std::fabs(d - e), 0.0f) / blend;
			d = std::min(d, e) - h * h * blend * 0.25f;
		}
		for (const Lump& l : lumps) { if (l.cut) { d = std::max(d, -away(l, p)); } }
		return d;
	};
	// One corner of the skin in every cell the surface passes through, joined up across the cells' edges.
	const int nx = static_cast<int>((hi.x - lo.x) / cell) + 2, ny = static_cast<int>((hi.y - lo.y) / cell) + 2, nz = static_cast<int>((hi.z - lo.z) / cell) + 2;
	auto at = [&](int x, int y, int z) { return static_cast<size_t>((z * ny + y) * nx + x); };
	auto spot = [&](int x, int y, int z) { return V3{lo.x + static_cast<float>(x) * cell, lo.y + static_cast<float>(y) * cell, lo.z + static_cast<float>(z) * cell}; };
	std::vector<float> f(static_cast<size_t>(nx * ny * nz));
	for (int z = 0; z < nz; ++z) { for (int y = 0; y < ny; ++y) { for (int x = 0; x < nx; ++x) { f[at(x, y, z)] = field(spot(x, y, z)); } } }
	std::vector<int32_t> corner(f.size(), -1);
	Mesh m;
	for (int z = 0; z + 1 < nz; ++z) for (int y = 0; y + 1 < ny; ++y) for (int x = 0; x + 1 < nx; ++x)
	{
		V3 sum;
		int n = 0;
		for (int e = 0; e < 12; ++e)
		{
			const int axis = e / 4, u = e & 1, v = (e >> 1) & 1;
			const int ax = axis == 0 ? 0 : u, ay = axis == 1 ? 0 : axis == 0 ? u : v, az = axis == 2 ? 0 : v;
			const int bx = ax + (axis == 0), by = ay + (axis == 1), bz = az + (axis == 2);
			const float p = f[at(x + ax, y + ay, z + az)], q = f[at(x + bx, y + by, z + bz)];
			if ((p < 0) == (q < 0)) { continue; }
			sum = sum + spot(x + ax, y + ay, z + az) + (spot(x + bx, y + by, z + bz) - spot(x + ax, y + ay, z + az)) * (p / (p - q));
			++n;
		}
		if (!n) { continue; }
		V3 p = sum * (1.0f / static_cast<float>(n)), g;
		for (int k = 0; k < 2; ++k)
		{
			const float h = cell * 0.25f;
			g = unit({field({p.x + h, p.y, p.z}) - field({p.x - h, p.y, p.z}), field({p.x, p.y + h, p.z}) - field({p.x, p.y - h, p.z}), field({p.x, p.y, p.z + h}) - field({p.x, p.y, p.z - h})});
			p = p - g * std::clamp(field(p), -cell * 0.4f, cell * 0.4f);  // settle exactly on the surface
		}
		V3 c;
		float weight = 0;
		for (const Lump& l : lumps)
		{
			if (l.cut) { continue; }
			const float w = std::pow(1 / (0.15f * blend + std::max(0.0f, away(l, p) + blend * 0.3f)), 4.0f);
			c = c + l.colour * w; weight += w;
		}
		corner[at(x, y, z)] = static_cast<int32_t>(m.at.size());
		m.at.push_back(p); m.out.push_back(g); m.colour.push_back(c * (1 / weight));
	}
	auto face = [&](int32_t a, int32_t b, int32_t c)
	{
		if (a < 0 || b < 0 || c < 0) { return; }
		const V3 A = m.at[static_cast<size_t>(a)], front = cross(m.at[static_cast<size_t>(c)] - A, m.at[static_cast<size_t>(b)] - A);
		if (dot(front, front) < 1e-10f) { return; }
		if (dot(front, m.out[static_cast<size_t>(a)] + m.out[static_cast<size_t>(b)] + m.out[static_cast<size_t>(c)]) < 0) { std::swap(b, c); }
		m.faces.insert(m.faces.end(), {a, b, c});
	};
	for (int z = 1; z + 1 < nz; ++z) for (int y = 1; y + 1 < ny; ++y) for (int x = 1; x + 1 < nx; ++x)
	{
		const bool in = f[at(x, y, z)] < 0;
		for (int axis = 0; axis < 3; ++axis)
		{
			if (in == (f[at(x + (axis == 0), y + (axis == 1), z + (axis == 2))] < 0)) { continue; }
			const int ux = axis == 1, uy = axis == 2, uz = axis == 0, vx = axis == 2, vy = axis == 0, vz = axis == 1;
			const int32_t a = corner[at(x, y, z)], b = corner[at(x - ux, y - uy, z - uz)], c = corner[at(x - ux - vx, y - uy - vy, z - uz - vz)], d = corner[at(x - vx, y - vy, z - vz)];
			face(a, b, c); face(a, c, d);
		}
	}
	return m;
}

// ================================================================ people
const Kin& kin(int folk)
{
	static const std::array<Kin, 13> all = []
	{
		std::array<Kin, 13> a{};
		auto dye = [&](size_t k, V3 x, V3 y, V3 z) { a[k].hide = true; a[k].hides = {x, y, z}; };
		// Half-elf, high elf, wood elf and dark elf: slight, with long ears.
		a[1].longEars = 0.62f; a[1].wide = 0.97f;
		a[2].longEars = 1.15f; a[2].wide = 0.9f; dye(2, {0.92f, 0.76f, 0.62f}, {0.86f, 0.7f, 0.51f}, {0.81f, 0.62f, 0.38f});
		a[3].longEars = 1; a[3].wide = 0.94f; dye(3, {0.58f, 0.32f, 0.15f}, {0.39f, 0.18f, 0.065f}, {0.7f, 0.44f, 0.23f});
		a[4].longEars = 1.1f; a[4].wide = 0.9f; dye(4, {0.2f, 0.24f, 0.37f}, {0.14f, 0.14f, 0.26f}, {0.27f, 0.23f, 0.38f});
		// Dwarf, halfling and gnome: short, with heads nearly as large as anyone's.
		a[5].wide = 1.36f; a[5].head = 1.22f; a[5].beards = true;
		a[6].wide = 1.14f; a[6].head = 1.3f; a[6].longEars = 0.4f;
		a[7].wide = 1.02f; a[7].head = 1.42f; a[7].wideEars = 0.62f;
		// Orc, half-orc and goblin.
		a[8].wide = 1.26f; a[8].longEars = 0.7f; a[8].tusks = true; dye(8, {0.21f, 0.32f, 0.14f}, {0.29f, 0.36f, 0.19f}, {0.15f, 0.23f, 0.12f});
		a[9].wide = 1.14f; a[9].longEars = 0.5f; a[9].tusks = true; dye(9, {0.45f, 0.4f, 0.23f}, {0.37f, 0.35f, 0.2f}, {0.54f, 0.39f, 0.24f});
		a[10].wide = 0.88f; a[10].head = 1.34f; a[10].wideEars = 1; dye(10, {0.34f, 0.45f, 0.1f}, {0.23f, 0.35f, 0.07f}, {0.45f, 0.42f, 0.1f});
		// Beastfolk and lizardfolk.
		a[11].wide = 1.06f; a[11].tuftEars = 1; a[11].muzzle = a[11].tail = true; dye(11, {0.58f, 0.28f, 0.085f}, {0.27f, 0.26f, 0.25f}, {0.72f, 0.55f, 0.35f});
		a[12].wide = 1.05f; a[12].lizard = a[12].tail = true; dye(12, {0.115f, 0.32f, 0.23f}, {0.21f, 0.35f, 0.08f}, {0.08f, 0.26f, 0.35f});
		return a;
	}();
	return all[static_cast<size_t>(folk >= 0 && folk < static_cast<int>(all.size()) ? folk : 0)];
}

namespace
{
constexpr float Thigh = 42, Shank = 39, Sole = 7, UpperArm = 28, LowerArm = 25, ShoulderUp = 46, NeckUp = 51;

V3 grey(float v) { return {v, v, v}; }
}

Mesh shape(Bit bit)
{
	using L = std::vector<Lump>;
	switch (bit)
	{
	case Bit::Torso:  // the upper half of a belted tunic. The joint is between the hips.
		return sculpt(L{{{0, -11, 41}, {0, 11, 41}, 10, 10, 1, 1}, {{1, 0, 33}, {0, 0, 18}, 12.5f, 11, 1.3f, 1}, {{0, 0, 10}, {0, 0, 1}, 11.5f, 12.5f, 1.28f, 1},
			{{-1, -16, 45.5f}, {-1, 16, 45.5f}, 6, 6, 1, 1}, {{0, 0, 47}, {0.5f, 0, 51}, 7.4f, 6.4f, 1, 1},
			{{0, 0, 11}, {0, 0, 9.5f}, 12.7f, 12.7f, 1.27f, 0.5f, grey(0.35f)}}, 3.1f, 4);
	case Bit::Hem:  // and its lower half, which hangs from the hips
		return sculpt(L{{{0, 0, 9}, {0, 0, -6}, 12, 15.5f, 1.25f, 1}, {{0, 0, -6}, {0, 0, -34}, 15.5f, 24, 0.95f, 1}, {{0, 0, -632}, {0, 0, -631}, 600, 600, 1, 1, grey(1), true}}, 3.1f, 4);
	case Bit::Skirt:  // from the waist to the ankles
		return sculpt(L{{{0, 0, 9}, {0, 0, -10}, 12, 16.5f, 1.22f, 1}, {{0, 0, -10}, {0, 0, -40}, 16.5f, 22, 1.02f, 1}, {{0, 0, -40}, {0, 0, -76}, 22, 30, 0.95f, 1}, {{0, 0, -680}, {0, 0, -679}, 600, 600, 1, 1, grey(1), true}}, 3.8f, 6);
	case Bit::Lap:  // the same skirt on someone sitting
		return sculpt(L{{{0, 0, 6}, {0, 0, 0}, 11.5f, 14, 1.25f, 1}, {{2, 0, -1}, {40, 0, -1}, 14, 12, 1.45f, 1}, {{42, 0, -4}, {44, 0, -32}, 11, 14, 1.4f, 1}}, 3.8f, 6);
	case Bit::UpperArm: return sculpt(L{{{0, 0, 0}, {0, 0, -UpperArm}, 6.2f, 4.6f, 1, 1}}, 2.7f, 3);
	case Bit::Forearm: return sculpt(L{{{0, 0, 0}, {0, 0, -UpperArm * 0.35f}, 4.7f, 4.9f, 1, 1}, {{0, 0, -UpperArm * 0.35f}, {0, 0, -LowerArm + 2}, 4.9f, 4.2f, 1, 1}}, 2.4f, 3);
	case Bit::Hand: return sculpt(L{{{0, 0, 2}, {0, 0, -3}, 2.6f, 3, 1, 1}, {{0, 0, -3}, {1, 0, -10}, 3, 2.3f, 0.6f, 1}, {{1, 0, -10}, {3, 0, -15}, 2.4f, 1.6f, 0.6f, 1}, {{2, 0, -4}, {5, 0, -10}, 1.4f, 1.1f, 1, 1}}, 1.4f, 1.5f);
	case Bit::Thigh: return sculpt(L{{{0, 0, 2}, {0, 0, -Thigh}, 7.8f, 5.7f, 1, 1}}, 3.2f, 3);
	case Bit::Shin: return sculpt(L{{{0, 0, 0}, {0, 0, -5}, 5.8f, 5.4f, 1, 1}, {{-1.5f, 0, -8}, {-1.5f, 0, -16}, 5.4f, 5.2f, 1, 1}, {{-0.5f, 0, -14}, {0, 0, -Shank + 2}, 5, 3.7f, 1, 1}}, 2.6f, 4);
	case Bit::Shoe: return sculpt(L{{{0, 0, 6}, {0, 0, 0}, 4.6f, 4.6f, 1, 1}, {{-3, 0, -2.6f}, {13, 0, -3.6f}, 4.4f, 3.3f, 1.05f, 1}, {{0, 0, 10}, {0, 0, 4}, 5, 4.8f, 1, 1, grey(0.7f)}}, 2.2f, 3);
	case Bit::Head:  // the joint is where the neck meets the shoulders
	{
		L face{{{-1, 0, -2}, {0, 0, 9}, 5.8f, 5, 1, 1}, {{-1, 0, 19}, {1.5f, 0, 20}, 8.6f, 8.2f, 0.9f, 1.12f}, {{3, 0, 13}, {5.2f, 0, 9.8f}, 5.6f, 3.2f, 1, 1},
			{{8.4f, 0, 19}, {10.6f, 0, 15.4f}, 0.9f, 1.35f, 0.9f, 1, {1.02f, 0.92f, 0.88f}}, {{8.7f, -1.2f, 11.7f}, {8.7f, 1.2f, 11.7f}, 0.95f, 0.95f, 1, 0.5f, {0.92f, 0.66f, 0.62f}}};
		for (float s : {-1.0f, 1.0f})
		{
			face.push_back({{8, s * 1.8f, 20.8f}, {6.8f, s * 5.2f, 20.6f}, 1.1f, 0.9f, 1, 1, grey(0.75f)});            // brow
			face.push_back({{5.6f, s * 3.9f, 15}, {5.6f, s * 3.9f, 15}, 2.4f, 2.4f, 1, 1, {1.03f, 0.9f, 0.87f}});         // cheek
			face.push_back({{-0.8f, s * 8, 19}, {0, s * 7.7f, 15.8f}, 1.8f, 1.2f, 0.6f, 1, {1, 0.88f, 0.84f}});          // ear
		}
		return sculpt(face, 1.35f, 2);
	}
	case Bit::Eyes:
	{
		L eyes;
		for (float s : {-1.0f, 1.0f})
		{
			eyes.push_back({{7.5f, s * 3.25f, 18.1f}, {7.5f, s * 3.35f, 18.1f}, 1.45f, 1.45f, 1.15f, 0.72f, {1.35f, 2.1f, 3}});
			eyes.push_back({{8.6f, s * 3.1f, 18.1f}, {8.6f, s * 3.1f, 18.1f}, 0.72f, 0.72f, 1, 1, {0.12f, 0.14f, 0.18f}});
		}
		return sculpt(eyes, 0.5f, 0.2f);
	}
	case Bit::Hair:
		return sculpt(L{{{-2.4f, 0, 21}, {0.4f, 0, 23}, 9.3f, 8.8f, 0.93f, 1.05f}, {{-6, 0, 18}, {-5.5f, 0, 11}, 6, 4.4f, 1.15f, 1}, {{4, -4, 27}, {5, 4, 28}, 3.4f, 3.4f, 1, 1}, {{11, 0, 15.5f}, {10, 0, 16}, 8.6f, 8.6f, 0.92f, 1, grey(1), true}}, 1.7f, 3);
	case Bit::LongHair:
		return sculpt(L{{{-2.4f, 0, 21}, {0.4f, 0, 23}, 9.5f, 9, 0.95f, 1.05f}, {{-5.5f, -5, 18}, {-6.5f, -6, 2}, 5, 4.2f, 1, 1}, {{-5.5f, 5, 18}, {-6.5f, 6, 2}, 5, 4.2f, 1, 1}, {{-7, 0, 14}, {-9, 0, -8}, 6, 3.5f, 1.2f, 1}, {{2, -7, 22}, {1, -8, 9}, 2.6f, 2.2f, 1, 1}, {{2, 7, 22}, {1, 8, 9}, 2.6f, 2.2f, 1, 1}, {{11.5f, 0, 14.5f}, {10, 0, 16}, 8.6f, 8.4f, 0.86f, 1, grey(1), true}}, 1.7f, 3);
	case Bit::Beard:
		return sculpt(L{{{5.5f, 0, 10}, {7, 0, 5}, 4.6f, 2.6f, 1.15f, 1}, {{3, -6, 14}, {6, -3, 9}, 2, 3, 1, 1}, {{3, 6, 14}, {6, 3, 9}, 2, 3, 1, 1}, {{9.4f, -2.6f, 12.6f}, {9.4f, 2.6f, 12.6f}, 1, 1, 1, 0.8f}, {{10.5f, 0, 11}, {9, 0, 11}, 1.5f, 1.5f, 1.4f, 0.5f, grey(1), true}}, 1.2f, 2);
	case Bit::Apron:
		return sculpt(L{{{10.5f, 0, 32}, {11.5f, 0, 12}, 2.4f, 2.4f, 4.4f, 1}, {{11.5f, 0, 10}, {13.5f, 0, -30}, 2.6f, 2.6f, 5.6f, 1}, {{0, 0, 11}, {0, 0, 9}, 12.9f, 12.9f, 1.3f, 1}}, 2.2f, 3);
	case Bit::Hat:
		return sculpt(L{{{-1, 0, 25}, {-1, 0, 30}, 10.2f, 8, 0.95f, 1}, {{-1, 0, 25}, {-0.9f, 0, 25}, 20, 20, 1, 0.1f, grey(0.9f)}, {{-1, 0, 8}, {-1, 0, 17}, 9.4f, 9.4f, 0.93f, 1, grey(1), true}}, 1.9f, 2);
	case Bit::Hammer: return sculpt(L{{{2, 0, -9}, {30, 0, -9}, 1.5f, 1.5f, 1, 1}, {{28, 0, -2}, {28, 0, -16}, 3.4f, 3.4f, 1, 1, grey(0.45f)}}, 1.2f, 1);
	case Bit::Mug: return sculpt(L{{{8, 0, -13}, {8, 0, -5}, 4.2f, 4.2f, 1, 1}, {{8, 0, -2}, {8, 0, 2}, 3.4f, 3.4f, 1, 1, grey(1), true}}, 1, 1);
	case Bit::Broom: return sculpt(L{{{0, 0, 40}, {0, 0, -78}, 1.4f, 1.4f, 1, 1}, {{0, 0, -74}, {0, 0, -96}, 3, 7, 1.3f, 1, {1.5f, 1.3f, 0.7f}}}, 1.6f, 2);
	case Bit::Bucket: return sculpt(L{{{2, 0, -34}, {2, 0, -18}, 10, 11.5f, 1, 1}, {{2, 0, -14}, {2, 0, -8}, 10, 12, 1, 1, grey(1), true}}, 1.8f, 1);
	case Bit::Stool: return sculpt(L{{{0, 0, -3}, {0.1f, 0, -3}, 17, 17, 1, 0.17f}, {{8, 8, -4}, {13, 13, -42}, 2.2f, 1.8f, 1, 1}, {{8, -8, -4}, {13, -13, -42}, 2.2f, 1.8f, 1, 1}, {{-9, 0, -4}, {-16, 0, -42}, 2.2f, 1.8f, 1, 1}}, 1.8f, 1.5f);
	case Bit::Blanket:  // over someone lying down, who points along X with the hips at the middle
		return sculpt(L{{{-32, 0, 3}, {72, 0, 0}, 12, 11, 2.3f, 1}, {{70, 0, 2}, {84, 0, 5}, 9, 10, 1.6f, 1}, {{0, 0, -31}, {20, 0, -31}, 200, 200, 1, 0.12f, grey(1), true}}, 3.4f, 7);
	case Bit::Far:  // a whole person, seen from far away. The feet are at the origin. White takes the colour of the clothes.
		return sculpt(L{{{0, 0, 128}, {0, 0, 72}, 15, 17, 1.25f, 1}, {{0, -7, 72}, {0, -8, 6}, 8, 6, 1, 1, grey(0.4f)}, {{0, 7, 72}, {0, 8, 6}, 8, 6, 1, 1, grey(0.4f)}, {{0, -20, 130}, {4, -23, 84}, 6, 4.5f, 1, 1}, {{0, 20, 130}, {4, 23, 84}, 6, 4.5f, 1, 1},
			{{0, 0, 142}, {0, 0, 160}, 6, 10, 1, 1, {2.2f, 1.6f, 1.2f}}, {{-3, 0, 163}, {0, 0, 165}, 9, 8, 1, 1, grey(0.35f)}}, 6, 4);
	case Bit::LongEars:  // narrow, swept back and up
	{
		L ears;
		for (float s : {-1.0f, 1.0f})
		{
			ears.push_back({{0, s * 7.8f, 17}, {-2.2f, s * 10.4f, 20.5f}, 1.9f, 1.7f, 0.5f, 1});
			ears.push_back({{-2.2f, s * 10.4f, 20.5f}, {-6.2f, s * 13.6f, 26.5f}, 1.7f, 0.25f, 0.5f, 1});
		}
		return sculpt(ears, 0.8f, 1);
	}
	case Bit::WideEars:  // broad, and standing out to the sides
	{
		L ears;
		for (float s : {-1.0f, 1.0f})
		{
			ears.push_back({{-0.5f, s * 7.8f, 17.5f}, {-2, s * 13, 19.5f}, 2.6f, 3, 0.4f, 1});
			ears.push_back({{-2, s * 13, 19.5f}, {-4, s * 20.5f, 22.5f}, 3, 0.4f, 0.4f, 1});
		}
		return sculpt(ears, 0.95f, 1);
	}
	case Bit::TuftEars:  // upright, on top of the head
	{
		L ears;
		for (float s : {-1.0f, 1.0f})
		{
			ears.push_back({{-0.5f, s * 5, 26}, {-1, s * 8, 39}, 4, 0.5f, 0.55f, 1});
			ears.push_back({{2, s * 5.3f, 27}, {1.3f, s * 7.6f, 36}, 2, 0.4f, 0.6f, 1, grey(0.45f)});
		}
		return sculpt(ears, 0.95f, 1);
	}
	case Bit::Muzzle:
		return sculpt(L{{{3, 0, 13.6f}, {14.5f, 0, 12}, 6.2f, 3.6f, 1.05f, 0.85f, grey(1.35f)}, {{15.5f, 0, 14.6f}, {17.4f, 0, 14}, 2.1f, 1.6f, 1.15f, 0.8f, grey(0.08f)}, {{6.5f, 0, 21}, {13.5f, 0, 15.5f}, 3, 2.4f, 1.1f, 1}, {{0, -7, 12}, {-3, -9, 7}, 4, 1, 0.7f, 1}, {{0, 7, 12}, {-3, 9, 7}, 4, 1, 0.7f, 1}}, 0.9f, 1.5f);
	case Bit::Tusks:
	{
		L tusks;
		for (float s : {-1.0f, 1.0f}) { tusks.push_back({{7.6f, s * 2.9f, 10.2f}, {9.9f, s * 3.6f, 15}, 1, 0.25f, 1, 1}); }
		return sculpt(tusks, 0.6f, 0.5f);
	}
	case Bit::Snout:  // a lizard's head: all of it but the crest
	{
		L head{{{3, 0, 16.5f}, {15, 0, 13.6f}, 6.8f, 3.4f, 1.05f, 0.72f}, {{2, 0, 12}, {13.5f, 0, 11}, 4.8f, 2.6f, 1.1f, 0.6f, {1.25f, 1.25f, 1}}, {{-3, 0, 20}, {-4, 0, 8}, 7.5f, 6.4f, 1, 1}};
		for (float s : {-1.0f, 1.0f})
		{
			head.push_back({{5.5f, s * 4.6f, 20.5f}, {2, s * 5, 21.5f}, 2, 1.8f, 1, 0.8f});
			head.push_back({{16.8f, s * 1.3f, 15.4f}, {16.8f, s * 1.3f, 15.4f}, 0.6f, 0.6f, 1, 1, grey(0.2f)});
			head.push_back({{7.2f, s * 5.9f, 19.2f}, {7.3f, s * 6, 19.2f}, 1.3f, 1.3f, 1, 1, {6, 2.4f, 0.3f}});
		}
		return sculpt(head, 0.95f, 1.2f);
	}
	case Bit::Crest:  // spines from the brow to the neck
	{
		L crest;
		for (int i = 0; i < 7; ++i)
		{
			const float a = 0.9f + 0.36f * static_cast<float>(i), x = std::cos(a) * 9 - 1, z = 18 + std::sin(a) * 9;
			crest.push_back({{x, 0, z}, {x - 3.5f, 0, z + 6.5f - std::fabs(static_cast<float>(i) - 2.5f) * 1.1f}, 1.9f, 0.35f, 0.45f, 1});
		}
		return sculpt(crest, 0.85f, 1);
	}
	case Bit::Tail:  // from the hips
		return sculpt(L{{{-9, 0, -2}, {-24, 0, -34}, 6.2f, 4.4f, 1, 1}, {{-24, 0, -34}, {-42, 0, -62}, 4.4f, 2.8f, 1, 1}, {{-42, 0, -62}, {-66, 0, -70}, 2.8f, 0.6f, 1, 1}}, 1.9f, 3);
	case Bit::GreatBeard:  // down to the belt, with two plaits
	{
		const V3 gold{3.2f, 2.3f, 0.8f};
		L beard{{{5, 0, 10}, {10.5f, 0, -4}, 6.2f, 5, 1.2f, 1}, {{10.5f, 0, -4}, {13, 0, -18}, 4.6f, 1.6f, 1.2f, 1}};
		for (float s : {-1.0f, 1.0f})
		{
			beard.push_back({{3, s * 6.5f, 15}, {7, s * 4, 8}, 2.4f, 3.6f, 1, 1});
			beard.push_back({{9.5f, s * 4.5f, 2}, {13, s * 6, -13}, 2, 1.3f, 1, 1});
			beard.push_back({{12.6f, s * 5.8f, -11}, {12.9f, s * 5.9f, -12.4f}, 2, 2, 1, 1, gold});
			beard.push_back({{9.8f, s * 0.8f, 13.4f}, {8.8f, s * 5, 11.8f}, 1.3f, 0.8f, 1, 0.8f});
		}
		return sculpt(beard, 1.2f, 1.5f);
	}
	default: return {};
	}
}

void Pose::towards(const Pose& other, float part)
{
	for (size_t i = 0; i < v.size(); ++i) { v[i] = mix(v[i], other.v[i], clamp01(part)); }
}

Pose brawl(float stride, float pace, float draw, float swipe, float time, float seed, bool armed)
{
	using P = Pose;
	Pose now = pose(Doing::Stand, 0, time * 1.6f, seed);
	now.towards(pose(Doing::Walk, stride, time, seed), std::min(1.0f, pace));
	auto& v = now.v;
	const float bob = std::sin(time * 5 + seed * 9) * 3, calm = std::max(0.0f, 1 - draw - swipe);
	const auto blend = [&](int which, float guard, float back, float out) { v[static_cast<size_t>(which)] = guard * calm + back * draw + out * swipe; };
	// Half turned, with the left hand in front, and the knees a little bent.
	blend(P::ShoulderL, 48 + bob, 58, 20); blend(P::ElbowL, 104, 110, 112);
	if (armed) { blend(P::ShoulderR, 46 + bob, 150, 62); blend(P::ElbowR, 78, 62, 10); }
	else { blend(P::ShoulderR, 34 + bob, 4, 92); blend(P::ElbowR, 116, 124, 6); }
	blend(P::Twist, 16, 34, -24); blend(P::Bend, 8, 2, 20);
	v[P::OutL] = 12; v[P::OutR] = 12 * (1 - swipe);
	v[P::Nod] = 6; v[P::Turn] = -v[P::Twist]; v[P::Tilt] = 0;
	const float set = 1 - std::min(1.0f, pace);
	v[P::HipL] += 20 * set; v[P::KneeL] += 24 * set; v[P::HipR] -= 8 * set; v[P::KneeR] += 16 * set; v[P::SplayL] += 5 * set; v[P::SplayR] += 7 * set;
	return now;
}

void shorten(Pose& pose)
{
	for (int i : {Pose::HipL, Pose::HipR, Pose::KneeL, Pose::KneeR}) { pose.v[static_cast<size_t>(i)] *= SkirtStride; }
}

Pose pose(Doing doing, float stride, float time, float seed)
{
	Pose p;
	auto& v = p.v;
	using P = Pose;
	const float breath = wave(time * 0.24f + seed), look = drift(time, seed), shift = drift(time * 0.7f, seed + 40);
	// At ease, with the weight wandering from foot to foot.
	v[P::ShoulderL] = 2 + breath; v[P::ShoulderR] = 2 + breath;
	v[P::OutL] = v[P::OutR] = 8; v[P::ElbowL] = 14 + 4 * look; v[P::ElbowR] = 16 - 4 * look;
	v[P::Bend] = 1 + breath * 0.6f; v[P::Lean] = shift * 2.5f; v[P::SplayL] = 4 + shift * 2; v[P::SplayR] = 4 - shift * 2;
	v[P::KneeL] = 3 + std::max(0.0f, shift) * 12; v[P::KneeR] = 3 + std::max(0.0f, -shift) * 12; v[P::HipL] = v[P::KneeL] * 0.5f; v[P::HipR] = v[P::KneeR] * 0.5f;
	v[P::Turn] = look * 26; v[P::Nod] = 3 + 4 * shift; v[P::Twist] = look * 5;

	auto sit = [&]
	{
		v[P::Drop] = 1; v[P::Lean] = 0; v[P::HipL] = 84; v[P::HipR] = 86; v[P::KneeL] = 86 + 6 * shift; v[P::KneeR] = 82 - 6 * shift; v[P::SplayL] = v[P::SplayR] = 7;
		v[P::ShoulderL] = v[P::ShoulderR] = 24; v[P::ElbowL] = v[P::ElbowR] = 62; v[P::OutL] = v[P::OutR] = 6; v[P::Bend] = 5 + breath;
	};
	switch (doing)
	{
	case Doing::Walk:
	{
		const float s = wave(stride), c = wave(stride + 0.25f);
		auto lift = [](float turns) { const float x = wave(turns + 0.25f); return x > 0 ? 8 + 50 * x * x : 8 + 8 * std::max(0.0f, wave(turns * 2 + 0.55f)); };  // the leg that swings forward bends
		v[P::HipL] = 4 + 26 * s; v[P::HipR] = 4 - 26 * s;
		v[P::KneeL] = lift(stride); v[P::KneeR] = lift(stride + 0.5f);
		v[P::HipL] += v[P::KneeL] * 0.22f; v[P::HipR] += v[P::KneeR] * 0.22f;
		v[P::SplayL] = v[P::SplayR] = 1;
		v[P::ShoulderL] = 2 - 24 * s; v[P::ShoulderR] = 2 + 24 * s; v[P::ElbowL] = 20 - 12 * s; v[P::ElbowR] = 20 + 12 * s; v[P::OutL] = v[P::OutR] = 6;
		v[P::Bend] = 5; v[P::Lean] = 2.2f * c; v[P::Twist] = 7 * s; v[P::Turn] = look * 14 - 7 * s; v[P::Nod] = 1;
		break;
	}
	case Doing::Sit: sit(); break;
	case Doing::Eat:
	{
		sit();
		const float bite = clamp01(wave(time * 0.16f + seed) * 2.2f);
		v[P::Bend] = 11; v[P::ShoulderR] = mix(34, 52, bite); v[P::ElbowR] = mix(66, 128, bite); v[P::ShoulderL] = 36; v[P::ElbowL] = 58; v[P::Nod] = 12 - 6 * bite;
		break;
	}
	case Doing::Drink:
	{
		sit();
		const float sip = clamp01(wave(time * 0.09f + seed) * 3 - 1.4f);
		v[P::ShoulderR] = mix(36, 66, sip); v[P::ElbowR] = mix(64, 116, sip); v[P::Nod] = 2 - 16 * sip; v[P::Turn] *= 1.3f;
		break;
	}
	case Doing::Read: sit(); v[P::Nod] = 26; v[P::Turn] *= 0.2f; v[P::ShoulderL] = v[P::ShoulderR] = 34; v[P::ElbowL] = v[P::ElbowR] = 74; v[P::OutL] = v[P::OutR] = -4; break;
	case Doing::Lie:
		v.fill(0);
		v[P::Recline] = 90; v[P::Drop] = 1; v[P::OutL] = v[P::OutR] = 9; v[P::ElbowL] = 30; v[P::ElbowR] = 40; v[P::SplayL] = v[P::SplayR] = 4; v[P::Turn] = std::sin(seed * 5) * 30; v[P::Bend] = breath * 0.8f; v[P::Nod] = 8;
		break;
	case Doing::Hammer:
	{
		// Slowly up, quickly down.
		const float t = time * 0.85f + seed, k = t - std::floor(t), up = k < 0.7f ? 0.5f - 0.5f * std::cos(k / 0.7f * Pi) : 0.5f + 0.5f * std::cos((k - 0.7f) / 0.18f * Pi) * (k < 0.88f ? 1.0f : 0) - (k >= 0.88f ? 0.5f : 0);
		v[P::ShoulderR] = mix(34, 128, up); v[P::ElbowR] = mix(34, 84, up); v[P::ShoulderL] = 38; v[P::ElbowL] = 48; v[P::Bend] = mix(20, 8, up); v[P::Twist] = mix(-8, 12, up); v[P::Nod] = 18; v[P::Turn] = 0;
		v[P::HipL] = 14; v[P::KneeL] = 16; v[P::HipR] = -6; v[P::KneeR] = 8;
		break;
	}
	case Doing::Knead:
	{
		const float s = wave(time * 0.55f + seed);
		v[P::ShoulderL] = 46 + 12 * s; v[P::ShoulderR] = 46 - 12 * s; v[P::ElbowL] = 48 - 18 * s; v[P::ElbowR] = 48 + 18 * s; v[P::Bend] = 14 + 3 * wave(time * 1.1f + seed * 2); v[P::Twist] = 5 * s; v[P::Nod] = 20; v[P::Turn] = look * 8;
		break;
	}
	case Doing::Sweep:
	{
		const float s = wave(time * 0.45f + seed);
		v[P::ShoulderR] = 34 + 12 * s; v[P::ElbowR] = 38 + 10 * s; v[P::ShoulderL] = 44 + 14 * s; v[P::ElbowL] = 62; v[P::OutL] = -8; v[P::Twist] = 16 * s; v[P::Bend] = 12; v[P::Nod] = 16; v[P::Turn] = -8 * s;
		break;
	}
	case Doing::Dig:
	{
		const float s = 0.5f + 0.5f * wave(time * 0.35f + seed);
		v[P::Bend] = mix(18, 52, s); v[P::ShoulderL] = v[P::ShoulderR] = mix(44, 66, s); v[P::ElbowL] = v[P::ElbowR] = mix(46, 18, s); v[P::HipL] = 22; v[P::KneeL] = 30; v[P::HipR] = 8; v[P::KneeR] = 26; v[P::Nod] = 6; v[P::Turn] = 0;
		break;
	}
	case Doing::Talk:
	{
		// Bursts of gesture between pauses, so that a crowd is never in step.
		const float say = clamp01(drift(time * 1.6f, seed + 9) * 2 + 0.5f), beat = wave(time * 0.9f + seed), other = wave(time * 0.67f + seed * 2);
		v[P::ShoulderR] = 6 + say * (24 + 10 * beat); v[P::ElbowR] = 20 + say * (62 + 16 * other); v[P::ShoulderL] = 4 + say * (12 + 8 * other); v[P::ElbowL] = 18 + say * (44 - 18 * beat); v[P::OutR] = 8 + say * 8; v[P::Turn] = look * 12; v[P::Nod] = 2 + 5 * wave(time * 0.5f + seed); v[P::Twist] = say * 4 * other;
		break;
	}
	case Doing::Pray:
		v[P::Drop] = -1; v[P::HipL] = v[P::HipR] = 4; v[P::KneeL] = v[P::KneeR] = 94; v[P::Bend] = 10 + breath * 1.5f; v[P::Lean] = 0; v[P::Nod] = 28; v[P::Turn] = 0; v[P::Twist] = 0; v[P::ShoulderL] = v[P::ShoulderR] = 38; v[P::ElbowL] = v[P::ElbowR] = 96; v[P::OutL] = v[P::OutR] = -10;
		break;
	case Doing::Mourn: v[P::Nod] = 32; v[P::Bend] = 9 + breath; v[P::Turn] = look * 6; v[P::ShoulderL] = v[P::ShoulderR] = 18; v[P::ElbowL] = v[P::ElbowR] = 58; v[P::OutL] = v[P::OutR] = -12; break;
	case Doing::Play:
	{
		const int game = static_cast<int>(std::fabs(seed) * 73) % 3;
		const float hop = std::fabs(wave(time * 0.8f + seed)), s = wave(time * 0.8f + seed);
		if (game == 0)  // hopping, with the arms flung out to the sides
		{
			v[P::KneeL] = v[P::KneeR] = 44 * (1 - hop) + 6; v[P::HipL] = v[P::HipR] = v[P::KneeL] * 0.5f; v[P::ShoulderL] = v[P::ShoulderR] = 8; v[P::OutL] = 18 + 72 * hop; v[P::OutR] = 18 + 72 * hop; v[P::ElbowL] = v[P::ElbowR] = 34 - 20 * hop; v[P::Twist] = 10 * s; v[P::Nod] = -4;
		}
		else if (game == 1)  // squatting over something on the ground
		{
			v[P::HipL] = 112; v[P::HipR] = 104; v[P::KneeL] = v[P::KneeR] = 128; v[P::SplayL] = v[P::SplayR] = 16; v[P::Bend] = 30; v[P::ShoulderR] = 56 + 14 * s; v[P::ElbowR] = 24 - 14 * s; v[P::ShoulderL] = 52; v[P::ElbowL] = 58; v[P::Nod] = 18; v[P::Turn] = look * 20; v[P::Lean] = 0;
		}
		else  // clapping hands
		{
			v[P::ShoulderL] = v[P::ShoulderR] = 34; v[P::ElbowL] = v[P::ElbowR] = 78; v[P::OutL] = v[P::OutR] = 14 - 26 * hop; v[P::Bend] = 3; v[P::Twist] = 8 * s; v[P::Lean] = 4 * s; v[P::KneeL] = 6 + 12 * hop; v[P::KneeR] = 6 + 12 * hop; v[P::HipL] = v[P::HipR] = v[P::KneeL] * 0.5f; v[P::Nod] = 0;
		}
		break;
	}
	case Doing::Dance:
	{
		// Hands joined in a ring, and everybody on the same beat: step, and hop on it.
		const float beat = time * 0.9f, s = wave(beat), hop = std::fabs(s);
		v[P::OutL] = v[P::OutR] = 62 + 10 * hop; v[P::ShoulderL] = v[P::ShoulderR] = 16; v[P::ElbowL] = v[P::ElbowR] = 26;
		v[P::KneeL] = 10 + 62 * clamp01(s); v[P::KneeR] = 10 + 62 * clamp01(-s); v[P::HipL] = v[P::KneeL] * 0.62f; v[P::HipR] = v[P::KneeR] * 0.62f;
		v[P::SplayL] = v[P::SplayR] = 7; v[P::Lean] = 5 * s; v[P::Bend] = 2; v[P::Nod] = -5; v[P::Turn] = -12 + look * 30; v[P::Twist] = 4 * s;
		break;
	}
	case Doing::Clap:
	{
		const float s = wave(time * 0.9f), hop = std::fabs(s);  // in time with the dancers
		v[P::ShoulderL] = v[P::ShoulderR] = 38 + look * 8; v[P::ElbowL] = v[P::ElbowR] = 76; v[P::OutL] = v[P::OutR] = 12 - 25 * hop; v[P::Lean] = 3 * s; v[P::KneeL] = v[P::KneeR] = 5 + 7 * hop; v[P::HipL] = v[P::HipR] = v[P::KneeL] * 0.5f; v[P::Turn] = look * 22; v[P::Nod] = -3;
		break;
	}
	case Doing::Throw:
	{
		const float s = 0.5f + 0.5f * wave(time * 0.4f + seed);
		v[P::ShoulderL] = v[P::ShoulderR] = mix(-10, 82, s * s); v[P::ElbowL] = v[P::ElbowR] = mix(50, 12, s); v[P::OutL] = v[P::OutR] = -6; v[P::Twist] = mix(38, -12, s); v[P::Bend] = mix(16, 2, s); v[P::HipL] = 20; v[P::KneeL] = 18; v[P::HipR] = -12; v[P::KneeR] = 10; v[P::Turn] = -v[P::Twist] * 0.7f; v[P::Nod] = -6;
		break;
	}
	default: break;
	}
	return p;
}

Body assemble(const Pose& pose, float seat)
{
	using P = Pose;
	const auto& v = pose.v;
	Body b;
	// First as if the hips were at height zero, then lift the whole body until it rests on something.
	b.hips = Joint::make({}, -v[P::Recline] * -1.0f, v[P::Lean] * 0.5f);
	b.torso = b.hips * Joint::make({}, -v[P::Bend], v[P::Lean] * 0.5f, v[P::Twist]);
	b.head = b.torso * Joint::make({0, 0, NeckUp}, -v[P::Nod] + v[P::Bend] * 0.6f, v[P::Tilt], v[P::Turn]);
	float lowest = 1e9f, knee = 1e9f;
	for (int s = 0; s < 2; ++s)
	{
		const float side = s ? 1.0f : -1.0f;
		const size_t i = static_cast<size_t>(s);
		b.upperArm[s] = b.torso * Joint::make({0, side * 20, ShoulderUp}, v[P::ShoulderL + i], side * v[P::OutL + i]);
		b.forearm[s] = b.upperArm[s] * Joint::make({0, 0, -UpperArm}, v[P::ElbowL + i], 0, -side * 14);
		b.hand[s] = b.forearm[s] * Joint::make({0, 0, -LowerArm}, 6);
		b.thigh[s] = b.hips * Joint::make({0, side * 8.5f, 0}, v[P::HipL + i], side * v[P::SplayL + i]);
		b.shin[s] = b.thigh[s] * Joint::make({0, 0, -Thigh}, -v[P::KneeL + i]);
		// Feet stay level, more or less, unless the leg is far back or lifted, or the person is lying or kneeling.
		const float slope = v[P::HipL + i] - v[P::KneeL + i];
		const float ankle = v[P::Recline] > 45 ? -18.0f : v[P::Drop] < -0.5f ? -50.0f : -slope + std::min(0.0f, slope + 16) * 0.75f;
		b.shoe[s] = b.shin[s] * Joint::make({0, 0, -Shank}, ankle, 0, side * 5);
		for (V3 p : {V3{-5, 0, -Sole}, V3{14, 0, -Sole}}) { lowest = std::min(lowest, b.shoe[s].point(p).z); }
		knee = std::min(knee, b.shin[s].at.z - 5);
	}
	const float drop = v[P::Drop], standing = -lowest, seated = seat + mix(12, 11, v[P::Recline] / 90), kneeling = -knee;
	const float up = drop >= 0 ? mix(standing, seated, drop) : mix(standing, kneeling, -drop);
	for (Joint* j : {&b.hips, &b.torso, &b.head, &b.upperArm[0], &b.upperArm[1], &b.forearm[0], &b.forearm[1], &b.hand[0], &b.hand[1], &b.thigh[0], &b.thigh[1], &b.shin[0], &b.shin[1], &b.shoe[0], &b.shoe[1]}) { j->at.z += up; }
	return b;
}

// ================================================================ beasts
namespace
{
// Length is from shoulder to hip. Heights are of those joints.
const Frame Frames[] = {
	//  long  shoulder hip track  fore shin  hind shin   neck (from the shoulder)  tail (from the hip)
	{16, 10, 12, 4, 5, 5, 7, 7, {5, 0, 4}, {-6, 0, 3}, 0.3f, false, false, {0.24f, 0.16f, 0.09f}},                  // hare
	{74, 74, 78, 9.5f, 35, 39, 38, 40, {14, 0, 14}, {-15, 0, 9}, 1, false, false, {0.2f, 0.125f, 0.075f}},          // deer
	{66, 46, 46, 11, 21, 25, 22, 24, {20, 0, 6}, {-18, 0, 10}, 0.5f, false, false, {0.075f, 0.055f, 0.04f}},        // boar
	{56, 48, 50, 9, 22, 26, 24, 26, {12, 0, 11}, {-13, 0, 9}, 1, false, false, {0.4f, 0.36f, 0.29f}},               // goat
	{128, 98, 104, 20, 46, 52, 51, 53, {28, 0, 14}, {-24, 0, 16}, 1, false, false, {0.055f, 0.04f, 0.03f}},       // aurochs
	{62, 50, 50, 8, 23, 27, 24, 26, {15, 0, 9}, {-13, 0, 5}, 0.3f, false, false, {0.17f, 0.16f, 0.15f}},            // wolf
	{100, 74, 72, 19, 36, 38, 35, 37, {28, 0, 10}, {-24, 0, 8}, 0.6f, false, false, {0.08f, 0.052f, 0.034f}},      // bear
	{30, 225, 130, 34, 88, 88, 62, 68, {22, 0, 40}, {0, 0, 0}, 0, true, false, {0.17f, 0.2f, 0.13f}},               // troll
	{122, 104, 102, 17, 50, 54, 50, 52, {24, 0, 26}, {-22, 0, 8}, 0.4f, false, true, {0.34f, 0.22f, 0.1f}},         // gryphon
	{8, 142, 88, 14, 30, 34, 43, 45, {2, 0, 14}, {0, 0, 0}, 0, true, false, {0.2f, 0.23f, 0.24f}},                  // wight
	{330, 175, 170, 50, 85, 90, 82, 88, {70, 0, 50}, {-60, 0, 10}, 0.2f, false, false, {0.16f, 0.045f, 0.03f}},      // wyrm
	{420, 46, 46, 1, 12, 12, 12, 12, {20, 0, 10}, {-20, 0, 0}, 0, false, false, {0.05f, 0.1f, 0.085f}},            // serpent, mostly under water
	{44, 40, 41, 6.5f, 18, 22, 19, 22, {11, 0, 7}, {-10, 0, 6}, 0.3f, false, false, {0.26f, 0.17f, 0.09f}},        // dog
	{23, 19, 20.5f, 3.6f, 8.5f, 10.5f, 9.5f, 11, {6, 0, 4}, {-5.5f, 0, 3}, 0.3f, false, false, {0.2f, 0.15f, 0.1f}},  // cat
	{104, 108, 112, 15, 51, 57, 55, 57, {26, 0, 16}, {-24, 0, 14}, 1, false, false, {0.15f, 0.08f, 0.04f}},        // horse
	{7, 13, 13, 2.6f, 6, 7, 6, 7, {4, 0, 6}, {-7, 0, -2}, 0, false, true, {0.16f, 0.115f, 0.08f}},                 // falcon
};
constexpr int Kinds = static_cast<int>(sizeof(Frames) / sizeof(Frames[0]));

struct Looks { float girth, belly, head, snout, headLong, neckLong, neckWide, ear, fine; };  // of the four-legged kinds
const Looks Look[] = {
	{6.5f, 7, 4, 2.2f, 5, 4, 3.4f, 11, 1.0f}, {15, 15.5f, 7.4f, 3.8f, 20, 40, 7, 13, 2.2f}, {22, 19, 12, 5.5f, 30, 8, 16, 9, 2.6f}, {15.5f, 17, 7, 4.2f, 17, 24, 7.5f, 11, 2.2f}, {34, 34, 15, 9.5f, 40, 34, 21, 15, 4},
	{14, 12, 8.4f, 3.6f, 19, 15, 9.5f, 8, 2}, {31, 32, 15, 7.5f, 25, 18, 21, 8, 3.6f}, {}, {27, 24, 12, 5, 22, 36, 13, 10, 3.4f}, {}, {62, 62, 26, 13, 75, 150, 26, 24, 8},
	{24, 22, 17, 10, 46, 120, 19, 0, 4.5f}, {12, 9.8f, 7.4f, 3.3f, 15, 13, 8, 9, 1.7f}, {5.4f, 5.4f, 4.5f, 1.9f, 5.2f, 5.5f, 4, 5, 0.9f}, {26, 24.5f, 11.5f, 6.8f, 38, 48, 17, 12, 3}, {4.8f, 4.3f, 3.3f, 1.1f, 2.6f, 2.5f, 3, 0, 0.6f},
};
}  // namespace

const Frame& frame(int kind) { return Frames[std::clamp(kind, 0, Kinds - 1)]; }

namespace
{
enum { Hare, Deer, Boar, Goat, Aurochs, Wolf, Bear, Troll, Gryphon, Wight, Wyrm, Serpent, Dog, Cat, Horse, Falcon };

/** The line of the face: where the neck ends, which way the nose points, and which way is up from there. */
struct Face { V3 poll, way, over; };
Face faceOf(int kind)
{
	const Looks& k = Look[kind];
	const float up = kind == Bear || kind == Boar || kind == Aurochs ? 0.35f : kind == Wolf || kind == Dog || kind == Cat ? 0.75f : kind == Wyrm ? 0.8f : kind == Serpent ? 2.4f : kind == Horse ? 0.85f : 1.25f, n = k.neckLong / std::sqrt(1 + up * up);
	const V3 way = unit({1, 0, kind == Boar ? -0.75f : -0.5f});
	return {{n, 0, n * up}, way, unit({-way.z, 0, way.x})};
}

/** How long the hair is, as a part of the girth, how wide each stroke of it, and how many strokes there are to a body as large as its own girth. */
struct Hair { float length, wide, thick; };
Hair hairOf(int kind)
{
	switch (kind)
	{
	case Hare: return {0.42f, 0.3f, 1.1f};
	case Deer: return {0.3f, 0.26f, 0.9f};
	case Boar: return {0.5f, 0.13f, 1.5f};
	case Goat: return {0.85f, 0.17f, 1.4f};
	case Aurochs: return {0.24f, 0.24f, 1};
	case Wolf: return {0.62f, 0.2f, 1.6f};
	case Bear: return {0.42f, 0.2f, 1.6f};
	case Gryphon: return {0.34f, 0.42f, 1.2f};
	case Wyrm: return {0.24f, 0.75f, 1.3f};
	case Serpent: return {0.3f, 0.7f, 0.9f};
	case Dog: return {0.36f, 0.24f, 1.1f};
	case Cat: return {0.4f, 0.24f, 1.1f};
	case Falcon: return {0.5f, 0.5f, 1};
	case Horse: return {0.17f, 0.3f, 1.5f};
	default: return {0, 0, 0};
	}
}

/** What the coat does to the colour: darker along the back, paler below, and the marks that each kind is known by. Up is from -1 to 1. */
V3 markOf(int kind, Limb limb, V3 at, float up, float luck)
{
	const Looks& k = Look[kind];
	const bool trunk = limb == Limb::Trunk, head = limb == Limb::Head, shin = limb == Limb::ForeShin || limb == Limb::HindShin;
	const float h = Frames[kind].long_ / 2, spine = clamp01((up - 0.55f) * 3);
	V3 c = grey(mix(1.12f, 0.86f, up * 0.5f + 0.5f));
	auto blend = [&](V3 to, float t) { c = c + (to - c) * clamp01(t); };
	switch (kind)
	{
	case Wolf: if (trunk) { blend(grey(0.42f), clamp01((up - 0.35f) * 2.2f)); blend({2.3f, 2.15f, 1.9f}, std::max(clamp01(-up * 1.5f), clamp01((at.x - h * 0.85f) / 14) * clamp01(0.7f - up))); } if (shin) { blend({1.6f, 1.45f, 1.25f}, 0.9f); } if (limb == Limb::Tail) { blend(grey(0.4f), at.z < -22 ? 1.0f : 0.2f); } if (head) { blend(grey(0.55f), spine); blend({2.6f, 2.45f, 2.2f}, clamp01(0.45f - up)); } break;
	case Bear: if (trunk) { blend({1.9f, 1.65f, 1.35f}, clamp01((at.x - h * 0.2f) / h) * spine * 0.8f); } if (shin) { blend(grey(0.68f), 1); } if (head) { blend({2.3f, 2.0f, 1.7f}, clamp01((at.x - k.neckLong - k.headLong * 0.35f) / 10) * 0.7f); } break;
	case Boar: blend(grey(0.35f), spine * 0.9f); if (trunk && luck > 0.75f) { blend({2.0f, 1.8f, 1.5f}, 0.7f); } if (shin) { blend(grey(0.5f), 1); } break;
	case Aurochs: if (trunk && std::fabs(at.y) < 4) { blend({3.4f, 3.2f, 2.8f}, spine * 0.9f); } if (head) { blend({3.2f, 3.1f, 3}, clamp01((at.x - k.neckLong - k.headLong * 0.62f) / 8) * 0.8f); } break;
	case Deer: if (trunk && luck > 0.83f && up > 0.05f && at.x < h * 0.7f) { blend({2.6f, 3.0f, 3.4f}, 0.85f); } else if (trunk) { blend(grey(0.62f), spine); } break;
	case Goat: if (trunk) { blend(grey(0.45f), spine * 0.8f); } if (shin) { blend(grey(0.3f), 1); } break;
	case Cat: case Dog: if (trunk) { blend(grey(0.7f), spine * 0.7f); } if (kind == Cat && std::sin(at.x * 1.5f) > 0.3f && up > -0.3f) { blend(grey(0.55f), 0.8f); } break;
	case Gryphon: if (trunk) { blend({0.6f, 0.6f, 0.62f}, clamp01((at.x - h * 0.3f) / (h * 0.5f)) * 0.7f); } break;
	case Wyrm: blend({0.45f, 0.5f, 0.6f}, spine); if (up < -0.5f) { blend({2.1f, 2.4f, 2.0f}, 0.6f); } break;
	case Horse: if (trunk) { blend(grey(0.8f), spine); } if (shin) { blend(grey(0.55f), 0.7f); } break;
	case Falcon: if (luck > 0.6f) { blend(grey(0.5f), 0.6f); } break;
	default: break;
	}
	return c;
}

/** Strokes of hair, feathers or scales, laid over the body the way they grow. */
void clothe(Mesh& m, int kind, Limb limb)
{
	const Hair hair = hairOf(kind);
	const Looks& k = Look[kind];
	clay::Dice d(static_cast<uint32_t>(kind) * 31u + static_cast<uint32_t>(limb) * 7u + 1u);
	const float girth = kind == Troll ? 44.0f : k.girth;
	const bool head = limb == Limb::Head;
	if (limb == Limb::Wing || kind == Wight) { return; }
	const Face face = kind == Troll ? Face{} : faceOf(kind);
	const V3 nose = face.poll + face.way * k.headLong;
	if (kind != Troll) { for (size_t i = 0; i < m.at.size(); ++i) { const V3 by = markOf(kind, limb, m.at[i], m.out[i].z, 0.5f); m.colour[i] = {m.colour[i].x * by.x, m.colour[i].y * by.y, m.colour[i].z * by.z}; } }
	if (kind == Horse && (head || limb == Limb::Tail))
	{
		// The mane falls to both sides of the neck, and a little of it over the forehead. The tail hangs in long strands.
		const V3 dark = grey(0.14f);
		if (head)
		{
			const V3 up = unit(face.poll), back = unit({-up.z, 0, up.x});
			for (int i = 0; i < 300; ++i)
			{
				// Rooted along the crest, in rows, and lying over the curve of the neck.
				const float t = d(-0.1f, 1.02f), side = i % 4 ? 1.0f : -1.0f, lean = d(0, 0.95f), round = k.neckWide * mix(1.1f, 0.84f, t);
				const V3 out = unit(back * std::cos(lean) + V3{0, side * std::sin(lean) / 0.72f, 0});
				const V3 root = face.poll * t + back * (round * std::cos(lean)) + V3{0, side * round * 0.72f * std::sin(lean), 0};
				const V3 falls = unit(V3{0, side * std::cos(lean) * 0.8f, 0} - back * (std::sin(lean) + 0.25f) + up * d(-0.55f, -0.1f) + V3{0, 0, -0.25f});
				clay::leaf(m, root, unit(falls + out * 0.12f), out, d(17, 30), d(3.5f, 6), dark * d(0.7f, 1.6f));
			}
			for (int i = 0; i < 26; ++i)
			{
				const V3 root = face.poll + face.over * (k.head * 0.84f) + face.way * d(-4, 3) + V3{0, d(-3.5f, 3.5f), 0};
				clay::leaf(m, root, unit(face.way + V3{0, d(-0.25f, 0.25f), 0} + face.over * d(-0.06f, 0.1f)), face.over, d(12, 20), d(2.5f, 4), dark * d(0.7f, 1.6f));
			}
		}
		else
		{
			for (int i = 0; i < 130; ++i)
			{
				const float t = d(0, 1), turn = d(0, 6.28f);
				const V3 out = unit({std::cos(turn), std::sin(turn), 0.15f}), root = V3{mix(-7, -12, t), 0, mix(-4, -44, t)} + out * (mix(3, 6, t) * 0.85f);
				clay::leaf(m, root, unit(V3{-0.06f, 0, -1} + out * d(-0.02f, 0.14f)), out, d(24, 40), d(3, 5.5f), dark * d(0.7f, 1.6f));
			}
			return;
		}
	}
	if (hair.length <= 0) { return; }
	const std::vector<int32_t> skin = m.faces;
	float all = 0;
	std::vector<float> upTo;
	auto P = [&](size_t i) { return m.at[static_cast<size_t>(skin[i])]; };
	for (size_t t = 0; t + 2 < skin.size(); t += 3) { const V3 c = cross(P(t + 1) - P(t), P(t + 2) - P(t)); all += std::sqrt(dot(c, c)) / 2; upTo.push_back(all); }
	const int strokes = std::min(620, static_cast<int>(all / (girth * girth) * 17 * hair.thick));
	for (int s = 0; s < strokes; ++s)
	{
		const size_t t = static_cast<size_t>(std::lower_bound(upTo.begin(), upTo.end(), d(0, all)) - upTo.begin()) * 3;
		if (t + 2 >= skin.size()) { continue; }
		float u = d(), v = d();
		if (u + v > 1) { u = 1 - u; v = 1 - v; }
		auto among = [&](const std::vector<V3>& of) { const V3 a = of[static_cast<size_t>(skin[t])]; return a + (of[static_cast<size_t>(skin[t + 1])] - a) * u + (of[static_cast<size_t>(skin[t + 2])] - a) * v; };
		const V3 at = among(m.at), out = unit(among(m.out)), paint = among(m.colour);
		float length = girth * hair.length * d(0.65f, 1.3f);
		if ((limb == Limb::ForeShin || limb == Limb::HindShin) && at.z < -0.8f * (limb == Limb::ForeShin ? Frames[kind].foreShin : Frames[kind].hindShin)) { continue; }
		V3 flow{-1, 0, -0.55f};
		if (limb != Limb::Trunk && !head) { flow = {-0.45f, 0, -1}; length *= limb == Limb::Tail ? 1.0f : limb == Limb::ForeShin || limb == Limb::HindShin ? 0.32f : 0.6f; }
		if (limb == Limb::Trunk && out.z > 0.75f && (kind == Boar || kind == Wolf)) { length *= 1.35f; }
		if (limb == Limb::Trunk && out.z < -0.3f && kind == Goat) { length *= 1.5f; flow = {-0.3f, 0, -1}; }
		if (head && kind != Troll)
		{
			// Short on the face, and none about the eyes and the nose. On the cheeks it stands out to the sides.
			const float back = dot(nose - at, face.way) / k.headLong;
			// Ears are smooth, and horns are bare.
			if (kind != Wyrm && kind != Serpent && back < 1.5f && dot(at - face.poll, face.over) > k.head * 0.86f) { continue; }
			if (back < 0.12f || (kind != Wyrm && kind != Serpent && back < 0.72f && dot(at - face.poll, face.over) > k.head * 0.1f)) { continue; }
			length *= back < 0.7f ? 0.35f : back < 1.1f ? 0.7f : 1.0f;
			flow = face.way * -1 + V3{0, at.y > 0 ? 0.45f : -0.45f, -0.35f};
		}
		const V3 along = unit(flow - out * dot(flow, out) + clay::any(d) * 0.22f);
		const float lift = kind == Horse ? 0.05f : kind == Wyrm || kind == Serpent ? 0.1f : 0.24f, light = kind == Horse ? d(0.87f, 1.16f) : d(0.72f, 1.3f);
		const V3 mark = d() > 0.5f ? markOf(kind, limb, at, out.z, 1) : V3{1, 1, 1};
		const V3 base = markOf(kind, limb, at, out.z, 0.5f);
		const V3 colour = mark.x == 1 && mark.y == 1 ? paint * light : V3{paint.x / std::max(0.05f, base.x) * mark.x, paint.y / std::max(0.05f, base.y) * mark.y, paint.z / std::max(0.05f, base.z) * mark.z} * light;
		clay::leaf(m, at - along * (length * 0.3f) - out * (length * 0.02f), unit(along + out * lift), unit(out + along * 0.12f), length, length * hair.wide * d(0.7f, 1.3f), colour);
	}
}

/** Eyes that catch the light, and a wet nose, set into the head once its skin is made. */
void look(Mesh& m, int kind)
{
	const Looks& k = Look[kind];
	const Face face = faceOf(kind);
	clay::Dice d(static_cast<uint32_t>(kind) + 5u);
	const bool hunts = kind == Wolf || kind == Cat || kind == Falcon || kind == Gryphon || kind == Wyrm || kind == Serpent;
	const float r = k.head * (kind == Deer ? 0.22f : kind == Cat || kind == Hare ? 0.17f : 0.16f) + 0.15f;
	const V3 iris = kind == Wyrm ? V3{6, 2.5f, 0.3f} : kind == Serpent ? V3{9, 7, 1} : V3{3.2f, 2.3f, 0.5f};
	if (kind == Wolf || kind == Bear || kind == Deer || kind == Dog || kind == Cat || kind == Hare || kind == Goat || kind == Aurochs)
	{
		// Where the skin ends, a little above the middle.
		const V3 line = face.poll + face.over * (k.snout * 0.35f);
		float reach = k.headLong;
		for (const V3& p : m.at) { const V3 off = p - line; const float along = dot(off, face.way); if (along > reach && dot(off, off) - along * along < k.snout * k.snout * 0.3f) { reach = along; } }
		const V3 tip = line + face.way * (reach - k.snout * 0.2f);
		const float wide = k.snout * (kind == Aurochs ? 0.95f : kind == Deer || kind == Goat ? 0.62f : kind == Hare || kind == Cat ? 0.34f : 0.66f);
		clay::blob(m, d, tip, {wide * 0.72f, wide, wide * 0.66f}, 5, 9, V3{0.016f, 0.014f, 0.013f} * (1 / std::max(0.02f, Frames[kind].colour.x)), 0.03f);
	}
	for (float s : {-1.0f, 1.0f})
	{
		const V3 side = unit(V3{0, s, 0} + face.way * (hunts || kind == Bear || kind == Dog ? 0.75f : 0.2f) + face.over * 0.25f);
		V3 at = face.poll + face.way * (k.headLong * 0.43f) + face.over * (k.head * 0.38f) + V3{0, s * k.head * 0.58f, 0};
		// Out to where the skin is.
		float far = 0;
		for (const V3& p : m.at) { const V3 off = p - at; const float along = dot(off, side); if (along > far && dot(off, off) - along * along < r * r * 1.2f && along < k.head * 0.6f) { far = along; } }
		at = at + side * std::max(0.0f, far - r * 0.45f);
		const V3 dark = V3{0.012f, 0.011f, 0.01f} * (1 / std::max(0.02f, Frames[kind].colour.x));
		clay::blob(m, d, at - side * (r * 0.16f), V3{1, 1, 1} * (r * 1.16f), 5, 9, dark, 0.02f);
		if (hunts) { clay::blob(m, d, at + side * (r * 0.36f), V3{1, 1, 1} * (r * 0.84f), 7, 12, iris, 0); clay::blob(m, d, at + side * (r * 0.82f), V3{1, 1, 1} * (r * 0.46f), 6, 10, dark, 0); }
		clay::blob(m, d, at + side * (r * (hunts ? 1.05f : 0.82f)) + face.over * (r * 0.42f) + face.way * (r * 0.2f), V3{1, 1, 1} * (r * 0.2f), 3, 5, V3{1, 1, 1} * (0.9f / std::max(0.02f, Frames[kind].colour.x)), 0.02f);
	}
}

Mesh body(int kind, Limb limb)
{
	const Frame& f = frame(kind);
	const Looks& k = Look[std::clamp(kind, 0, Kinds - 1)];
	using L = std::vector<Lump>;
	const V3 pale = kind == Deer || kind == Hare || kind == Wolf ? V3{1.9f, 2.1f, 2.4f} : kind == Gryphon ? V3{1.7f, 1.9f, 2.4f} : grey(0.8f), dark = grey(0.35f), bone = kind == Aurochs ? V3{5, 7, 8} : V3{1.3f, 1.8f, 2.4f}, eye = grey(0.03f);
	if (f.upright)
	{
		const bool troll = kind == Troll;
		const float g = troll ? 1 : 0.4f, back = f.shoulder - f.hip;
		switch (limb)
		{
		case Limb::Trunk:  // the joint is between the hips
			return sculpt(L{{{0, -30 * g, 0}, {0, 30 * g, 0}, 30 * g, 30 * g, 1, 1}, {{12 * g, 0, back * 0.25f}, {4 * g, 0, back * 0.6f}, 44 * g, 46 * g, 1.2f, 1, troll ? V3{1.25f, 1.2f, 1.2f} : grey(1)}, {{0, -f.track * 1.35f, back}, {0, f.track * 1.35f, back}, 27 * g, 27 * g, 1, 1}, {{-14 * g, 0, back * 0.95f}, {-6 * g, 0, back * 1.15f}, 30 * g, 22 * g, 1.4f, 1}}, troll ? 7 : 3, troll ? 24 : 8);
		case Limb::Head:
			if (troll) { return sculpt(L{{{0, 0, 0}, {14, 0, 6}, 24, 22, 1, 1}, {{16, 0, 12}, {26, 0, 0}, 19, 17, 1.05f, 1}, {{38, 0, 10}, {48, 0, 0}, 5, 8, 1, 1, {1.3f, 0.95f, 0.95f}}, {{34, -14, 17}, {34, 14, 17}, 6, 6, 1, 1}, {{39, -9, 10}, {39, -9, 10}, 3.4f, 3.4f, 1, 1, eye}, {{39, 9, 10}, {39, 9, 10}, 3.4f, 3.4f, 1, 1, eye}, {{12, -21, 10}, {0, -36, 22}, 6, 2, 1, 1}, {{12, 21, 10}, {0, 36, 22}, 6, 2, 1, 1}, {{40, -9, -9}, {43, -10, 2}, 3, 1, 1, 1, {3.2f, 2.5f, 3.0f}}, {{40, 9, -9}, {43, 10, 2}, 3, 1, 1, 1, {3.2f, 2.5f, 3.0f}}}, 3, 7); }
			return sculpt(L{{{0, 0, -6}, {0, 0, 8}, 5, 5, 1, 1}, {{-1, 0, 18}, {2, 0, 19}, 9, 8.6f, 0.9f, 1.1f, bone}, {{5, 0, 10}, {6, 0, 8}, 5, 3.6f, 0.9f, 1, bone}, {{9, -3.6f, 17.5f}, {9, -3.6f, 17.5f}, 2.7f, 2.7f, 1, 1, eye}, {{9, 3.6f, 17.5f}, {9, 3.6f, 17.5f}, 2.7f, 2.7f, 1, 1, eye}, {{-4, 0, 22}, {-8, 0, -4}, 10, 11, 1.1f, 1, dark}}, 1.3f, 2);
		case Limb::Fore: return sculpt(L{{{0, 0, 0}, {0, 0, -f.foreLeg}, 21 * g, 15 * g, 1, 1}}, troll ? 5 : 2.4f, 4);
		case Limb::ForeShin: return sculpt(L{{{0, 0, 0}, {0, 0, -f.foreShin * 0.8f}, 16 * g, 14 * g, 1, 1}, {{2 * g, 0, -f.foreShin * 0.85f}, {8 * g, 0, -f.foreShin}, 15 * g, 13 * g, 0.8f, 1, dark * 2}}, troll ? 5 : 2, 6);
		case Limb::Hind: return sculpt(L{{{0, 0, 0}, {0, 0, -f.hindLeg}, 27 * g, 19 * g, 1, 1}}, troll ? 5 : 2.6f, 4);
		case Limb::HindShin: return sculpt(L{{{0, 0, 0}, {0, 0, -f.hindShin + 10 * g}, 19 * g, 15 * g, 1, 1}, {{-4 * g, 0, -f.hindShin + 9 * g}, {30 * g, 0, -f.hindShin + 7 * g}, 12 * g, 9 * g, 1.3f, 1}}, troll ? 5 : 2.4f, 6);
		default: return {};
		}
	}
	switch (limb)
	{
	case Limb::Trunk:  // the joint is midway between shoulders and hips, at their height
	{
		if (kind == Serpent)
		{
			// Three coils, each lower than the one before it, with a fin along the back.
			L c;
			constexpr int Bends = 22;
			auto at = [&](int i) { const float t = static_cast<float>(i) / Bends; return V3{f.long_ * (0.5f - t), 18 * std::sin(t * 9), 34 * std::cos(t * Pi * 6) * (1 - 0.55f * t) - 6 - 14 * t}; };
			for (int i = 0; i < Bends; ++i)
			{
				const float thick = mix(22, 8, static_cast<float>(i) / Bends);
				c.push_back({at(i), at(i + 1), thick, thick * 0.96f, 0.85f, 1});
				if (i % 2) { c.push_back({at(i) + V3{0, 0, thick * 0.8f}, at(i) + V3{-9, 0, thick * 1.7f}, thick * 0.22f, 1.2f, 0.4f, 1, {0.9f, 2.0f, 2.1f}}); }
			}
			return sculpt(c, 6, 5);
		}
		if (kind == Horse)  // a deep chest, a level back, withers, and a round rump
		{
			return sculpt(L{{{30, 0, -6}, {-28, 0, 0}, 28, 26, 0.84f, 1}, {{54, 0, -3}, {37, 0, -4}, 23, 28, 0.76f, 1}, {{-35, 0, 1}, {-54, 0, 1}, 26, 23, 0.9f, 1}, {{45, 0, 16}, {-30, 0, 16}, 11, 10, 0.8f, 1},
				{{76, 0, 15}, {47, 0, 2}, 19, 27, 0.72f, 1}}, 3.6f, 14);
		}
		const float h = f.long_ / 2, rise = f.hip - f.shoulder;
		L b{{{h, 0, 0}, {h * 0.5f, 0, -k.girth * 0.12f}, k.girth, k.girth * 1.02f, 0.78f, 1.08f}, {{h * 0.5f, 0, -k.girth * 0.18f}, {-h * 0.45f, 0, 0}, k.belly, k.belly * 0.9f, 0.86f, 1}, {{-h * 0.5f, 0, rise}, {-h, 0, rise * 1.0f}, k.belly * 0.92f, k.girth * 0.92f, 0.84f, 1},
			{{h + f.neck.x * 0.7f, 0, f.neck.z * 0.6f}, {h, 0, 0}, k.neckWide * 1.12f, k.girth * 0.8f, 0.8f, 1}, {{h * 0.4f, 0, -k.girth * 0.86f}, {-h * 0.4f, 0, -k.belly * 0.72f}, k.belly * 0.3f, k.belly * 0.3f, 1.6f, 1, pale}};
		if (kind == Aurochs || kind == Bear || kind == Boar) { b.push_back({{h * 0.95f, 0, k.girth * 0.45f}, {h * 0.4f, 0, k.girth * 0.35f}, k.girth * 0.7f, k.girth * 0.55f, 0.7f, 1, grey(kind == Boar ? 0.6f : 0.85f)}); }
		if (kind == Goat) { b.push_back({{h * 0.8f, 0, -k.girth * 0.5f}, {-h * 0.8f, 0, -k.girth * 0.45f}, k.girth * 0.8f, k.girth * 0.75f, 0.95f, 1, grey(1.15f)}); }
		if (kind == Deer) { b.push_back({{-h * 1.15f, 0, rise}, {-h * 1.2f, 0, rise - 4}, 7, 7, 0.9f, 1, pale}); }
		return sculpt(b, k.fine * 1.35f, k.girth * 0.5f);
	}
	case Limb::Head:  // neck and head together. The joint is at the base of the neck.
	{
		// The neck runs forward and up, and the head hangs from its end.
		const Face line = faceOf(kind);
		const V3 poll = line.poll, way = line.way, over = line.over, nose = poll + way * k.headLong;
		L b{{{-k.neckWide * 0.3f, 0, 0}, poll, k.neckWide * 1.15f, k.neckWide * 0.8f, 0.72f, 1}, {poll + way * (k.head * 0.2f), poll + way * (k.headLong * 0.45f), k.head, k.head * 0.8f, 0.86f, 1}, {poll + way * (k.headLong * 0.45f) - over * (k.head * 0.12f), nose, k.head * 0.72f, k.snout, 0.85f, 1}, {nose + over * (k.snout * 0.35f), nose + way * (k.snout * 0.5f) + over * (k.snout * 0.3f), k.snout * 0.72f, k.snout * 0.6f, 0.95f, 1, kind == Boar ? V3{2, 1.7f, 1.6f} : dark}};
		if (kind == Deer || kind == Wolf || kind == Goat) { b.push_back({poll + way * (k.headLong * 0.5f) - over * (k.head * 0.55f), nose - over * (k.snout * 0.4f), k.head * 0.34f, k.snout * 0.55f, 1, 1, pale}); }
		if (kind == Dog || kind == Cat) { b.push_back({poll + way * (k.head * 0.2f), poll, k.head * 1.05f, k.head, 1, 1}); }
		if (kind == Dog) { b.push_back({nose + over * (k.snout * 0.4f), nose + way * 1.5f + over * (k.snout * 0.4f), 1.5f, 1.3f, 1, 1, dark}); }
		if (kind == Falcon) { b.push_back({nose - way * 0.5f, nose + way * 1.6f - over * 1.5f, 1.1f, 0.25f, 0.7f, 1, {1.2f, 1.3f, 0.9f}}); }
		if (kind == Horse)  // the crest under the mane, the cheeks, and the nostrils
		{
			b.push_back({{-k.neckWide * 0.8f, 0, 13}, poll + over * (k.head * 0.6f) - way * 3, 3.6f, 3, 0.6f, 1, dark});
			b.push_back({poll + way * 9 - over * 5, poll + way * 14 - over * 4, 10, 8, 0.66f, 1});
			for (float s : {-1.0f, 1.0f}) { const V3 at = nose + over * (k.snout * 0.35f) + way * (k.snout * 0.7f) + V3{0, s * k.snout * 0.6f, 0}; b.push_back({at, at - way * 1.5f + over, 1.5f, 1.2f, 1, 1, eye}); }
			b.push_back({poll + way * (k.headLong * 0.25f) + over * (k.head * 0.66f), nose + over * (k.snout * 0.7f), 2.6f, 2, 0.8f, 0.5f, V3{3.2f, 4.2f, 6.5f}});
		}
		if (kind == Serpent) { for (int i = 0; i < 5; ++i) { const V3 foot{-8, 0, 20}, root = foot + (poll - foot) * (static_cast<float>(i) / 4); b.push_back({root + V3{-14, 0, 2}, root + V3{-34, 0, 12}, 5, 1.5f, 0.35f, 1.4f, {0.9f, 2.0f, 2.1f}}); } }
		if (kind == Deer) { b.push_back({{k.neckWide * 0.7f, 0, 0}, poll - over * 6, 4, 3.4f, 1, 1, pale}); }
		if (kind == Gryphon) { b.push_back({nose - way * 4, nose + way * 8 - over * 8, 5, 1.4f, 0.7f, 1, {2, 2.1f, 0.6f}}); b.push_back({{0, 0, 4}, poll, k.neckWide * 1.2f, k.neckWide * 0.95f, 0.95f, 1, pale}); }
		if (kind == Goat) { b.push_back({nose - way * 5 - over * 5, nose - way * 7 - over * 16, 2.6f, 0.8f, 1, 1, pale}); }
		if (kind == Bear || kind == Wolf) { b.push_back({poll + way * (k.headLong * 0.1f) - over * 2, poll, k.head * 1.1f, k.head * 1.1f, 1, 1}); }
		for (float s : {-1.0f, 1.0f})
		{
			const V3 crown = poll + over * (k.head * 0.72f) + V3{0, s * k.head * 0.55f, 0};
			b.push_back({poll + way * (k.headLong * 0.42f) + over * (k.head * 0.36f) + V3{0, s * k.head * 0.62f, 0}, poll + way * (k.headLong * 0.44f) + over * (k.head * 0.36f) + V3{0, s * k.head * 0.62f, 0}, k.head * 0.17f + 0.25f, k.head * 0.17f + 0.25f, 1, 1, eye});
			if (kind == Hare) { b.push_back({crown, crown + V3{-5, s * 1.6f, 10}, 1.3f, 1, 0.8f, 1, grey(0.9f)}); }
			else if (kind == Bear) { b.push_back({crown, crown + V3{-1, s * 3, 3}, 4.6f, 3.8f, 1, 1}); }
			else if (kind == Falcon || kind == Serpent) { if (kind == Serpent) { b.push_back({crown, crown + V3{-26, s * 13, 9}, 5, 1.5f, 0.5f, 1.4f, {0.9f, 2.0f, 2.1f}}); } }
			else if (kind == Dog) { b.push_back({crown - over, crown + V3{-2, s * 4.4f, -7}, 2.4f, 2.7f, 1, 1, grey(0.6f)}); }
			else if (kind == Cat) { b.push_back({crown - over * 0.5f, crown + V3{-0.5f, s * 0.9f, 3.6f}, 1.7f, 0.5f, 1, 1, grey(0.75f)}); }
			else if (kind == Horse) { b.push_back({crown, crown + V3{-1, s * 2, 11}, 3, 0.9f, 1, 1}); }
			else if (kind == Wolf || kind == Gryphon) { b.push_back({crown - over * 2, crown + V3{-1, s * 1.8f, k.ear * 1.15f}, 3.8f, 0.9f, 1.1f, 1, grey(0.6f)}); }
			else { b.push_back({crown - over * 2, crown + V3{-k.ear * 0.35f, s * k.ear * 0.85f, k.ear * 0.25f}, k.ear * 0.17f, k.ear * 0.13f, 1, 1.4f}); }
			if (kind == Deer)
			{
				const V3 root = crown + V3{0, -s * 1.5f, 1}, fork = root + V3{-12, s * 9, 15}, bend = fork + V3{-2, s * 9, 16}, tip = bend + V3{12, s * 1, 14};
				b.push_back({root, fork, 1.7f, 1.5f, 1, 1, bone}); b.push_back({fork, bend, 1.5f, 1.3f, 1, 1, bone}); b.push_back({bend, tip, 1.3f, 0.8f, 1, 1, bone});
				b.push_back({root + V3{-1, s, 2}, root + V3{11, s * 4, 11}, 1.3f, 0.8f, 1, 1, bone}); b.push_back({fork, fork + V3{11, s * 3, 11}, 1.3f, 0.8f, 1, 1, bone}); b.push_back({bend, bend + V3{-7, s * 2, 11}, 1.2f, 0.8f, 1, 1, bone});
			}
			if (kind == Goat) { V3 p = crown; for (int i = 0; i < 4; ++i) { const float a = 1.9f + 0.45f * static_cast<float>(i); const V3 q = p + V3{std::cos(a) * 8, s * 1.6f, std::sin(a) * 8}; b.push_back({p, q, 2.4f - 0.45f * static_cast<float>(i), 2 - 0.45f * static_cast<float>(i), 1, 1, dark * 1.4f}); p = q; } }
			if (kind == Aurochs) { const V3 out = crown + V3{4, s * 20, 6}, tip = out + V3{16, s * 3, 22}; b.push_back({crown, out, 4.6f, 3.8f, 1, 1, bone}); b.push_back({out, tip, 3.8f, 1.6f, 1, 1, bone}); }
			if (kind == Boar) { b.push_back({nose - way * 5 - over * 3 + V3{0, s * 4, 0}, nose - way * 2 + over * 5 + V3{0, s * 7.5f, 0}, 1.5f, 1, 1, 1, {9, 11, 13}}); }
			if (kind == Wyrm) { b.push_back({crown, crown + V3{-46, s * 16, 26}, 8, 2.5f, 1, 1, dark}); }
		}
		return sculpt(b, k.fine * (kind == Deer || kind == Goat ? 0.62f : 0.8f), std::max(1.6f, k.head * 0.3f));
	}
	case Limb::Tail:
	{
		if (kind == Serpent) { return {}; }
		if (kind == Dog) { return sculpt(L{{{2, 0, 0}, {-10, 0, 5}, 2.3f, 2, 1, 1}, {{-10, 0, 5}, {-17, 0, 15}, 2, 1.2f, 1, 1}}, 1.1f, 1.5f); }
		if (kind == Cat) { return sculpt(L{{{1, 0, 0}, {-8, 0, 1}, 1.2f, 1.1f, 1, 1}, {{-8, 0, 1}, {-14, 0, 8}, 1.1f, 1, 1, 1}, {{-14, 0, 8}, {-14.5f, 0, 15}, 1, 0.8f, 1, 1, grey(0.6f)}}, 0.6f, 0.8f); }
		if (kind == Horse) { return sculpt(L{{{6, 0, -3}, {-7, 0, -5}, 4, 3.6f, 1, 1, dark}, {{-7, 0, -5}, {-12, 0, -36}, 4, 6.5f, 0.9f, 1, dark}, {{-12, 0, -36}, {-12, 0, -66}, 6.5f, 2.5f, 0.9f, 1, dark}}, 2.2f, 3); }
		if (kind == Falcon) { return sculpt(L{{{2, 0, 0}, {-6.5f, 0, -6}, 1.5f, 2.0f, 1.2f, 0.5f, grey(0.75f)}}, 0.5f, 0.5f); }
		if (kind == Hare) { return sculpt(L{{{0, 0, 0}, {-2, 0, 2}, 2.4f, 2.4f, 1, 1, {4, 6, 9}}}, 0.8f, 1); }
		if (kind == Deer || kind == Goat || kind == Bear) { return sculpt(L{{{2, 0, 0}, {-5, 0, -7}, 3.4f, 2, 1, 1, kind == Deer ? pale : grey(1)}}, 1.2f, 1); }
		if (kind == Boar) { return sculpt(L{{{2, 0, 0}, {-5, 0, -12}, 1.8f, 1.2f, 1, 1}, {{-5, 0, -12}, {-5, 0, -18}, 1.6f, 1.6f, 1, 1, dark}}, 1, 1); }
		if (kind == Wolf) { return sculpt(L{{{3, 0, 0}, {-10, 0, -14}, 3.6f, 5.4f, 1, 1}, {{-10, 0, -14}, {-14, 0, -32}, 5.4f, 2, 1, 1, dark * 1.6f}}, 1.8f, 3); }
		const float s = kind == Wyrm ? 3.4f : 1;
		return sculpt(L{{{4 * s, 0, 0}, {-14 * s, 0, -30 * (kind == Wyrm ? 0.5f : 1)}, kind == Wyrm ? 34.0f : 4.2f, kind == Wyrm ? 24.0f : 2.6f, 1, 1}, {{-14 * s, 0, -30 * (kind == Wyrm ? 0.5f : 1)}, {-18 * s * (kind == Wyrm ? 3.5f : 1), 0, kind == Wyrm ? -60.0f : -66.0f}, kind == Wyrm ? 24.0f : 2.6f, kind == Wyrm ? 5.0f : 2.2f, 1, 1}, {{-18 * s, 0, -62}, {-18 * s, 0, -78}, kind == Wyrm ? 1.0f : 5.0f, kind == Wyrm ? 1.0f : 3.0f, 1, 1, dark}}, kind == Wyrm ? 6.0f : 1.8f, 3);
	}
	case Limb::Fore: case Limb::Hind:
	{
		if (kind == Serpent || (kind == Falcon && limb == Limb::Fore)) { return {}; }
		const bool hind = limb == Limb::Hind;
		if (kind == Horse)
		{
			if (hind) { return sculpt(L{{{-3, 0, 2}, {2, 0, -20}, 22, 15, 0.42f, 1}, {{2, 0, -20}, {0, 0, -55}, 14, 7, 0.62f, 1}}, 2.4f, 6); }
			return sculpt(L{{{2, 0, 0}, {-1, 0, -20}, 17, 11, 0.5f, 1}, {{-1, 0, -20}, {0, 0, -51}, 10.5f, 6, 0.75f, 1}}, 2.2f, 5);
		}
		const float len = hind ? f.hindLeg : f.foreLeg, top = k.girth * (hind ? 0.62f : 0.5f), end = std::max(1.5f, k.girth * (kind == Bear || kind == Wyrm ? 0.36f : 0.23f));
		return sculpt(L{{{hind ? k.girth * 0.12f : 0, 0, k.girth * 0.1f}, {0, 0, -len * 0.45f}, top, end * 1.45f, hind ? 0.46f : 0.52f, 1}, {{0, 0, -len * 0.4f}, {0, 0, -len}, end * 1.45f, end, 1, 1}}, k.fine, top * 0.4f);
	}
	case Limb::ForeShin: case Limb::HindShin:
	{
		if (kind == Serpent || (kind == Falcon && limb == Limb::ForeShin)) { return {}; }
		const bool hind = limb == Limb::HindShin, paws = kind == Dog || kind == Cat || kind == Falcon || kind == Hare || kind == Wolf || kind == Bear || kind == Gryphon || kind == Wyrm;
		if (kind == Horse)  // the knee or the hock, a lean shank, the fetlock, and the hoof
		{
			const float s = hind ? 1.12f : 1;
			return sculpt(L{{{hind ? -2.5f : 0.5f, 0, 2}, {0, 0, -7}, 6.4f * s, 4.8f * s, 0.85f, 1}, {{0, 0, -7}, {0, 0, -43}, 4.5f * s, 3.7f * s, 0.9f, 1}, {{-0.8f, 0, -43}, {0, 0, -45}, 4.9f, 4.7f, 0.95f, 1}, {{0, 0, -45}, {3.5f, 0, -50}, 4, 4.3f, 1, 1},
				{{3.5f, 0, -51.5f}, {5, 0, -53.5f}, 5, 6.2f, 1, 0.58f, grey(0.15f)}}, 1.7f, 2);
		}
		const float len = hind ? f.hindShin : f.foreShin, r = std::max(1.3f, k.girth * (kind == Bear || kind == Wyrm ? 0.34f : 0.2f)), thin = r * (paws ? 0.8f : 0.62f);
		L b{{{0, 0, 0}, {0, 0, -len + r * 1.2f}, r, thin, 1, 1, kind == Deer ? grey(0.8f) : grey(1)}};
		if (paws) { b.push_back({{0, 0, -len + r * 0.8f}, {r * 1.5f, 0, -len + r * 0.7f}, r * 0.95f, r * 0.75f, 1.15f, 0.9f, grey(0.8f)}); }
		else { b.push_back({{0, 0, -len + r * 1.4f}, {r * 0.5f, 0, -len + r * 0.65f}, r * 0.85f, r, 1, 0.9f, grey(0.15f)}); }
		return sculpt(b, std::max(0.6f, k.fine * 0.75f), r * 0.6f);
	}
	case Limb::Wing:  // folded along the flank. The joint is at the shoulder.
	{
		if (!f.wings) { return {}; }
		const float s = kind == Falcon ? 0.125f : f.long_ / 122;
		L b{{{4 * s, 0, 4 * s}, {-20 * s, 0, 26 * s}, 8 * s, 7 * s, 0.6f, 1}};
		for (int i = 0; i < 5; ++i) { const float t = static_cast<float>(i); b.push_back({{(-6 - 5 * t) * s, 0, (22 - 7 * t) * s}, {(-150 + 17 * t) * s, 0, (12 - 13 * t) * s}, 8 * s, 3.4f * s, 0.4f, 1, grey(0.95f - 0.1f * t)}); }
		return sculpt(b, 3.6f * s, 3 * s);
	}
	default: return {};
	}
}
}  // namespace

Mesh shape(int kind, Limb limb)
{
	kind = std::clamp(kind, 0, Kinds - 1);
	Mesh m = body(kind, limb);
	if (m.faces.empty()) { return m; }
	clothe(m, kind, limb);
	if (limb == Limb::Head && !frame(kind).upright) { look(m, kind); }
	return m;
}

void spread(BeastBody& body, int kind, float beat, float glide)
{
	const Looks& k = Look[std::clamp(kind, 0, Kinds - 1)];
	const float flap = mix(34, 5, clamp01(glide)) * wave(beat) + 8, size = kind == kFalcon ? 1.5f : 1.9f, h = frame(kind).long_ / 2;
	for (int i = 0; i < 2; ++i)
	{
		const float side = i ? 1.0f : -1.0f;
		Joint w = body.trunk * Joint::make({h * 0.6f, side * k.girth * 0.6f, k.girth * 0.55f}, 0, -side * flap) * Joint::make({}, 0, 0, -side * 82) * Joint::make({}, 0, side * 84);
		w.x = w.x * size; w.y = w.y * size; w.z = w.z * size;
		body.wing[i] = w;
	}
}

Mesh saddle()
{
	const V3 hide{0.15f, 0.065f, 0.028f}, worn{0.24f, 0.115f, 0.05f}, cloth{0.28f, 0.05f, 0.045f}, hem{0.42f, 0.3f, 0.1f}, iron{0.3f, 0.3f, 0.32f};
	// The cloth, the seat with its pommel and cantle, the flaps, the girth under the belly, and stirrups on their leathers.
	std::vector<Lump> l{{{19, 0, 2.5f}, {-22, 0, 3}, 28.2f, 27.6f, 0.93f, 0.97f, cloth}, {{24, 0, 2.5f}, {-31, 0, 3}, 27.6f, 27, 0.93f, 0.97f, hem}, {{11, 0, 27.5f}, {-12, 0, 28.5f}, 7.5f, 9, 1.5f, 0.5f, worn},
		{{15, -5, 29}, {15, 5, 29}, 4, 4, 1, 1, hide}, {{16, 0, 31}, {18, 0, 37}, 3.6f, 2.4f, 1.3f, 1, hide}, {{-17, -10, 31}, {-17, 10, 31}, 3.6f, 3.6f, 1, 1, hide}, {{-18, -6, 35}, {-18, 6, 35}, 2.8f, 2.8f, 1, 1, hide}};
	for (float s : {-1.0f, 1.0f})
	{
		l.push_back({{5, s * 23, 16}, {3, s * 28.5f, -4}, 8, 6.5f, 0.28f, 1, hide});
		l.push_back({{2, s * 29.5f, 4}, {3, s * 31, -28}, 2, 1.8f, 0.9f, 1, worn});
		for (float e : {-1.0f, 1.0f}) { l.push_back({{3, s * 31, -28}, {3 + e * 5.5f, s * 31, -38}, 1.1f, 1.1f, 1, 1, iron}); }
		l.push_back({{-3, s * 31, -39}, {9, s * 31, -39}, 1.3f, 1.3f, 2.2f, 0.8f, iron});
	}
	for (int i = 0; i < 9; ++i)
	{
		auto at = [](int n) { const float t = (static_cast<float>(n) / 9 - 0.5f) * Pi * 1.15f; return V3{5, std::sin(t) * 24.6f, -6 - std::cos(t) * 28.6f}; };
		l.push_back({at(i), at(i + 1), 2, 2, 1, 1, hide});
	}
	return sculpt(l, 1.9f, 0.7f);
}

Mesh bridle()
{
	const V3 hide{0.13f, 0.055f, 0.025f}, iron{0.42f, 0.42f, 0.44f};
	const Looks& k = Look[Horse];
	const Face f = faceOf(Horse);
	std::vector<Lump> l;
	auto ring = [&](float along, float wide, float tall, float low, float thick)
	{
		auto at = [&](int n) { const float t = static_cast<float>(n) / 12 * 2 * Pi; return f.poll + f.way * along + V3{0, std::sin(t) * wide, 0} + f.over * (std::cos(t) * tall + low); };
		for (int i = 0; i < 12; ++i) { l.push_back({at(i), at(i + 1), thick, thick, 1, 1, hide}); }
	};
	ring(k.headLong * 0.68f, 7.2f, 8.4f, -0.6f, 0.95f);
	ring(k.headLong * 0.2f, 10.4f, 12.2f, -0.3f, 0.95f);
	for (float s : {-1.0f, 1.0f})
	{
		const V3 bit = f.poll + f.way * (k.headLong * 0.84f) - f.over * 1.6f + V3{0, s * 6.6f, 0};
		l.push_back({f.poll + f.way * (k.headLong * 0.2f) + V3{0, s * 10.6f, 0}, f.poll + f.way * (k.headLong * 0.68f) - f.over * 0.8f + V3{0, s * 7.6f, 0}, 0.95f, 0.95f, 1, 1, hide});
		l.push_back({f.poll + f.way * (k.headLong * 0.68f) - f.over * 0.8f + V3{0, s * 7.6f, 0}, bit, 0.95f, 0.9f, 1, 1, hide});
		l.push_back({bit, bit, 1.9f, 1.9f, 0.5f, 1, iron});
	}
	return sculpt(l, 0.8f, 0.3f);
}

Mesh reins()
{
	const V3 hide{0.13f, 0.055f, 0.025f};
	const Face f = faceOf(Horse);
	std::vector<Lump> l;
	for (float s : {-1.0f, 1.0f})
	{
		const V3 path[] = {f.poll + f.way * (Look[Horse].headLong * 0.84f) - f.over * 1.6f + V3{0, s * 6.8f, 0}, {42, s * 13, 8}, {22, s * 16.5f, 5}, {0, s * 17, 9}, {-22, s * 15, 17}, {-42, s * 9, 17.5f}, {-56, 0, 16}};
		for (int i = 0; i < 6; ++i) { l.push_back({path[i], path[i + 1], 0.85f, 0.85f, 1, 1, hide}); }
	}
	return sculpt(l, 0.8f, 0.2f);
}

float backOf(int kind) { return frame(kind).shoulder + Look[std::clamp(kind, 0, Kinds - 1)].girth * 0.95f; }

float strideOf(int kind, float pace)
{
	const Frame& f = frame(kind);
	return 4 * (f.hindLeg + f.hindShin) * std::sin(mix(20, 34, clamp01(pace - 1)) * Deg) * mix(1, 1.6f, clamp01(pace - 1));
}

BeastBody assemble(int kind, float stride, float pace, float graze, float rest, float time, float seed, float ready, float swipe)
{
	const Frame& f = frame(kind);
	const float go = clamp01(pace), run = clamp01(pace - 1), look = drift(time * 1.4f, seed), swing = mix(20, 34, run) * go;
	BeastBody b;
	if (f.upright)
	{
		const bool troll = kind == 7;
		const float s = wave(stride), stoop = (troll ? 16.0f : 6.0f) + 3 * wave(time * 0.2f + seed) - 20 * ready + 24 * swipe, busy = 1 - std::max(ready, swipe);
		b.trunk = Joint::make({0, 0, 0}, -stoop, 3 * go * wave(stride + 0.25f), 6 * s * go);
		b.head = b.trunk * Joint::make({f.neck.x, 0, f.shoulder - f.hip + (troll ? 12.0f : 6.0f)}, stoop, 0, look * 28);
		float lowest = 1e9f;
		for (int i = 0; i < 2; ++i)
		{
			const float side = i ? 1.0f : -1.0f, beat = i ? -s : s, bent = 8 + go * 44 * std::max(0.0f, wave(stride + (i ? 0.75f : 0.25f)));
			b.leg[i] = b.trunk * Joint::make({0, side * f.track * (troll ? 1.75f : 1.5f), f.shoulder - f.hip}, stoop - (swing * beat - 4) * busy + 150 * ready + 62 * swipe, side * (troll ? 12.0f : 5.0f) * busy);
			b.shin[i] = b.leg[i] * Joint::make({0, 0, -f.foreLeg}, 24 + 8 * look + 20 * ready - 14 * swipe);
			b.leg[i + 2] = Joint::make({0, side * f.track * 0.8f, 0}, swing * beat + bent * 0.4f, side * 3);
			b.shin[i + 2] = b.leg[i + 2] * Joint::make({0, 0, -f.hindLeg}, -bent);
			lowest = std::min(lowest, b.shin[i + 2].point({0, 0, -f.hindShin}).z);
		}
		b.tail = b.trunk;
		for (Joint* j : {&b.trunk, &b.head, &b.tail, &b.leg[0], &b.leg[1], &b.leg[2], &b.leg[3], &b.shin[0], &b.shin[1], &b.shin[2], &b.shin[3]}) { j->at.z -= lowest; }
		return b;
	}
	// A walk moves opposite corners together. A gallop throws the fore and hind pairs in turn.
	const float phase[4] = {0, 0.5f, mix(0.5f, 0.42f, run), mix(0, 0.55f, run)}, forePair[4] = {0, 0.1f, 0.5f, 0.6f};
	const float buck = 7 * run * wave(stride), sink = rest * (f.shoulder * 0.62f);
	// Bears and the great ones rear up. Horned heads go down, and wolves crouch.
	const bool rears = kind == 6 || kind == 10 || kind == kHorse, butts = kind == 2 || kind == 4;
	const float rear = (rears ? (kind == 6 ? 52.0f : 24.0f) * ready + 12 * swipe : kind == kSerpent ? 0 : 5 * swipe - 7 * ready), crouch = rears || kind == kSerpent ? 0 : ready;
	b.trunk = Joint::make({0, 0, 0}, buck + rear);
	float lowest = 1e9f;
	const float h = f.long_ / 2, rise = f.hip - f.shoulder;
	for (int i = 0; i < 4; ++i)
	{
		const bool hind = i >= 2;
		const float side = i % 2 ? 1.0f : -1.0f, at = stride + mix(phase[i], forePair[i], run), s = wave(at), lift = std::max(0.0f, wave(at + 0.25f));
		const float upper = hind ? f.hindLeg : f.foreLeg, lower = hind ? f.hindShin : f.foreShin;
		// Hind legs bend backwards at the hock, forelegs at the wrist.
		float up = swing * s + (hind ? 16.0f : -6.0f) + lift * go * (hind ? 14.0f : 20.0f), down = (hind ? -30.0f : 7.0f) - lift * go * mix(44, 70, run);
		up = mix(up, hind ? 62.0f : 48.0f, rest); down = mix(down, hind ? -138.0f : -140.0f, rest);
		up += (hind ? -rear : 0) + (hind ? 20.0f : 16.0f) * crouch + (hind || !rears ? 0 : 30 * ready + (side > 0 ? 62.0f : 20.0f) * swipe);
		down += (hind ? -40.0f : -44.0f) * crouch;
		b.leg[i] = b.trunk * Joint::make({hind ? -h : h, side * f.track, hind ? rise : 0}, up, side * rest * 10);
		b.shin[i] = b.leg[i] * Joint::make({0, 0, -upper}, down);
		if (hind && rest < 0.5f) { b.shin[i] = b.shin[i] * Joint::make({}, 14 * (1 - rest)); }
		lowest = std::min(lowest, b.shin[i].point({0, 0, -lower}).z);
	}
	const float up = mix(-lowest + run * go * 10 * std::fabs(wave(stride)), f.shoulder - sink, rest);
	const float nod = go * 4 * wave(stride * 2) + 2 * wave(time * 0.2f + seed), chew = graze * 3 * wave(time * 0.7f + seed);
	b.head = b.trunk * Joint::make({h + f.neck.x, 0, f.neck.z}, -graze * f.grazing * (kind == 1 || kind == 3 ? 104.0f : 62.0f) + nod + chew - run * 14 - buck * 0.7f - rear * 0.8f - (butts ? 34 * ready + 30 * swipe : kind == 10 || kind == kSerpent ? 46 * swipe - 30 * ready : 12 * ready - 14 * swipe), 0, look * 30 * (1 - graze * 0.6f) * (1 - run));
	b.tail = b.trunk * Joint::make({-h + f.tail.x, 0, rise + f.tail.z}, 6 * wave(time * 0.6f + seed) - run * 40, 0, 16 * wave(time * 0.43f + seed * 3));
	for (int i = 0; i < 2; ++i) { b.wing[i] = b.trunk * Joint::make({h * 0.8f, (i ? 1.0f : -1.0f) * Look[kind].girth * 0.74f, Look[kind].girth * 0.3f}, 0, (i ? -1.0f : 1.0f) * (6 + 2 * wave(time * 0.25f + seed)), (i ? 1.0f : -1.0f) * -3); }
	for (Joint* j : {&b.trunk, &b.head, &b.tail, &b.leg[0], &b.leg[1], &b.leg[2], &b.leg[3], &b.shin[0], &b.shin[1], &b.shin[2], &b.shin[3], &b.wing[0], &b.wing[1]}) { j->at.z += up; }
	return b;
}
}  // namespace hz::figure
