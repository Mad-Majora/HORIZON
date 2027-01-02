#include "HorizonDepths.h"

#include "HorizonClay.h"

#include <array>

namespace hz::depths
{
namespace
{
using namespace clay;
using K = HallKind;
float f(int v) { return static_cast<float>(v); }
size_t ix(int i) { return static_cast<size_t>(i); }

constexpr float Lane = 0.78f, Lintel = 2.35f;  // half the width of a doorway, and its height
const V3 oak{0.115f, 0.062f, 0.03f}, iron{0.06f, 0.055f, 0.05f}, bone{0.55f, 0.5f, 0.38f}, moss{0.1f, 0.15f, 0.05f}, gilt{0.6f, 0.38f, 0.08f}, silver{0.5f, 0.52f, 0.55f}, spore{0.12f, 0.75f, 0.55f}, soot{0.04f, 0.035f, 0.03f};

enum class Skin { Courses, Slabs, Cave };
Skin skinOf(K k)
{
	switch (k)
	{
	case K::Shaft: case K::Gallery: case K::Mouth: case K::Tunnel: case K::Cavern: case K::Pool: case K::Bones: case K::Den: case K::Hoard: return Skin::Cave;
	case K::Mound: case K::Ring: case K::Graves: case K::Tomb: return Skin::Slabs;
	default: return Skin::Courses;
	}
}
bool open(K k)
{
	switch (k)
	{
	case K::Gate: case K::Street: case K::Cottage: case K::Forge: case K::Barn: case K::Temple: case K::Gatehouse: case K::Yard: case K::Mound: case K::Mouth: case K::Porch: case K::Cloister: return true;
	default: return false;
	}
}
float tallOf(K k)
{
	switch (k)
	{
	case K::GreatHall: case K::Nave: case K::Cavern: case K::Ring: case K::Den: return 5.2f;
	case K::Pool: case K::Tomb: case K::Shrine: case K::Chapel: return 4.3f;
	case K::Passage: case K::Tunnel: case K::Gallery: case K::Cellar: return 2.9f;
	default: return 3.5f;
	}
}
V3 stoneOf(MarkKind kind, K k, float level)
{
	V3 c = kind == MarkKind::Ruin ? V3{0.25f, 0.215f, 0.17f} : kind == MarkKind::Fort ? V3{0.2f, 0.2f, 0.205f} : kind == MarkKind::Battlefield ? V3{0.17f, 0.15f, 0.115f} : kind == MarkKind::Lair ? V3{0.16f, 0.14f, 0.12f} : V3{0.4f, 0.37f, 0.3f};
	if (k == K::Shaft || k == K::Gallery) { c = {0.15f, 0.125f, 0.105f}; }
	return c * (level < 0 ? 0.8f : 1.0f);
}

/** One side of a room, seen from within it: across runs along it, and out points into the room. */
struct Front { V3 foot, across, out; float wide = 0; V3 at(float a, float up, float proud = 0) const { return foot + across * a + out * proud + V3{0, 0, up}; } };
Front sideOf(const Chamber& c, int s)  // north, east, south, west
{
	switch (s)
	{
	case 0: return {{c.x, c.y, c.floor}, {1, 0, 0}, {0, 1, 0}, c.w};
	case 1: return {{c.x + c.w, c.y, c.floor}, {0, 1, 0}, {-1, 0, 0}, c.h};
	case 2: return {{c.x, c.y + c.h, c.floor}, {1, 0, 0}, {0, -1, 0}, c.w};
	default: return {{c.x, c.y, c.floor}, {0, 1, 0}, {1, 0, 0}, c.h};
	}
}
float ripple(V3 p) { return std::sin(p.x * 1.7f + std::sin(p.y * 1.3f)) * 0.5f + std::sin(p.y * 2.1f + p.z * 1.9f) * 0.3f + std::sin(p.z * 2.6f + p.x * 0.8f + p.y) * 0.3f; }

/** A piece of wall from (a, low) to (b, high). Ragged ones have lost some of their upper courses. */
void fill(Mesh& m, Dice& d, const Front& w, float a, float low, float b, float high, Skin skin, V3 colour, bool ragged)
{
	if (b - a < 0.02f || high - low < 0.02f) { return; }
	if (skin == Skin::Cave)
	{
		const int cols = std::max(1, static_cast<int>((b - a) / 0.42f + 0.5f)), rows = std::max(1, static_cast<int>((high - low) / 0.42f + 0.5f));
		const int32_t first = static_cast<int32_t>(m.at.size());
		for (int r = 0; r <= rows; ++r)
		{
			for (int c = 0; c <= cols; ++c)
			{
				const V3 p = w.at(a + (b - a) * f(c) / f(cols), low + (high - low) * f(r) / f(rows));
				const float edge = c == 0 || c == cols ? 0.25f : 1.0f, bulge = std::max(0.01f, (0.18f + 0.2f * ripple(p * 1.4f) + 0.09f * ripple(p * 3.7f) + d(-0.03f, 0.03f)) * edge);
				const V3 lit = unit(w.out + any(d) * 0.55f + V3{0, 0, 0.15f});
				put(m, p + w.out * bulge, lit, mix(colour * (0.75f + 0.5f * bulge * 2 + d(-0.1f, 0.1f)), moss * 0.8f, p.z - w.foot.z < 0.5f ? 0.35f : 0.0f));
			}
		}
		for (int r = 0; r < rows; ++r) { for (int c = 0; c < cols; ++c) { const int32_t i = first + r * (cols + 1) + c; face(m, i, i + 1, i + cols + 1); face(m, i + 1, i + cols + 2, i + cols + 1); } }
		return;
	}
	quad(m, w.at(a, low), w.at(b, low), w.at(b, std::min(high, low + 3.3f)), w.at(a, std::min(high, low + 3.3f)), w.out, colour * 0.35f);  // the dark of the joints
	if (!ragged && high - low > 3.3f) { quad(m, w.at(a, low + 3.3f), w.at(b, low + 3.3f), w.at(b, high), w.at(a, high), w.out, colour * 0.35f); }
	const float course = skin == Skin::Slabs ? 0.95f : 0.42f, length = skin == Skin::Slabs ? 0.85f : 0.8f;
	const float crumble = d(0, Tau);
	for (float z = low; z < high - 0.05f;)
	{
		const float up = std::min(high, z + course * d(0.8f, 1.2f));
		for (float x = a - (static_cast<int>(z / course) % 2 ? length * 0.5f : 0.0f); x < b - 0.02f;)
		{
			const float to = x + length * d(0.7f, 1.35f), l = std::max(a, x) + 0.015f, r = std::min(b, to) - 0.015f;
			x = to;
			if (r - l < 0.04f) { continue; }
			if (ragged && z - w.foot.z > 3.2f && z - w.foot.z > 3.9f + 1.0f * std::sin(l * 0.9f + crumble) + d(-0.35f, 0.35f)) { continue; }
			const float proud = d(0.015f, skin == Skin::Slabs ? 0.16f : 0.07f), high2 = up - 0.02f;
			V3 c = colour * d(0.78f, 1.2f);
			c = mix(c, moss, std::max(0.0f, d(-0.9f, 0.5f) + (z - w.foot.z < 0.6f ? 0.25f : 0.0f) + (ragged && z - w.foot.z > 3 ? 0.35f : 0.0f)));
			const V3 p0 = w.at(l, z, proud), p1 = w.at(r, z, proud), p2 = w.at(r, high2, proud * d(0.6f, 1.1f)), p3 = w.at(l, high2, proud * d(0.6f, 1.1f));
			quad(m, p0, p1, p2, p3, unit(w.out + any(d) * 0.16f), c);
			quad(m, p3, p2, w.at(r, high2), w.at(l, high2), {0, 0, 1}, c * 1.1f);
			quad(m, p0, p3, w.at(l, high2), w.at(l, z), w.across * -1, c * 0.7f); quad(m, p1, p2, w.at(r, high2), w.at(r, z), w.across, c * 0.7f);
		}
		z = up;
	}
}

struct Hole { float mid; int gap; };

/** The floor, or a ceiling when it faces down. */
void sheet(Mesh& m, Dice& d, const Chamber& c, float z, bool up, Skin skin, V3 colour, const V3* pit, bool grassy)
{
	const int nx = std::max(2, static_cast<int>(c.w / 0.8f)), ny = std::max(2, static_cast<int>(c.h / 0.8f));
	const float sx = c.w / f(nx), sy = c.h / f(ny);
	for (int j = 0; j < ny; ++j)
	{
		for (int i = 0; i < nx; ++i)
		{
			const float x = c.x + f(i) * sx, y = c.y + f(j) * sy;
			if (pit && std::fabs(x + sx / 2 - pit->x) < 0.62f + sx / 2 && std::fabs(y + sy / 2 - pit->y) < 0.85f + sy / 2)
			{
				// Cut round the stairwell.
				const float l = std::min(std::max(pit->x - 0.62f, x), x + sx), r = std::min(std::max(pit->x + 0.62f, x), x + sx), t = std::min(std::max(pit->y - 0.85f, y), y + sy), b = std::min(std::max(pit->y + 0.85f, y), y + sy);
				auto bit = [&](float x0, float y0, float x1, float y1) { if (x1 - x0 > 0.01f && y1 - y0 > 0.01f) { quad(m, {x0, y0, z + 0.012f}, {x1, y0, z + 0.012f}, {x1, y1, z + 0.012f}, {x0, y1, z + 0.012f}, {0, 0, 1}, colour * 0.9f); } };
				bit(x, y, x + sx, t); bit(x, b, x + sx, y + sy); bit(x, t, l, b); bit(r, t, x + sx, b);
				continue;
			}
			const V3 out = unit(V3{0, 0, up ? 1.0f : -1.0f} + any(d) * (skin == Skin::Cave ? 0.3f : 0.08f));
			auto lift = [&](float px, float py) { const float deep = skin == Skin::Cave ? 0.3f * std::fabs(ripple(V3{px, py, z} * 1.3f)) : 0.0f; return V3{px, py, up ? z + 0.012f + deep * 0.12f : z - deep}; };
			V3 paint = colour * d(0.78f, 1.15f);
			if (skin == Skin::Cave)
			{
				// Trodden earth and bare rock run into each other.
				auto ground = [&](float px, float py) { const float k = ripple(V3{px, py, z} * 0.9f), far = std::min({px - c.x, c.x + c.w - px, py - c.y, c.y + c.h - py}); return put(m, lift(px, py), unit(V3{0.25f * ripple({py, px, 1}), 0.25f * ripple({px, py, 2}), up ? 1.0f : -1.0f}), mix(colour * (0.85f + 0.3f * k), up ? mix(V3{0.1f, 0.075f, 0.05f}, moss, grassy ? 0.7f : 0.1f) : V3{0.05f, 0.05f, 0.045f}, up ? std::min(0.8f, far * 0.5f) : 0.3f)); };
				const int32_t q0 = ground(x, y), q1 = ground(x + sx, y), q2 = ground(x + sx, y + sy), q3 = ground(x, y + sy); face(m, q0, q1, q2); face(m, q0, q2, q3);
			}
			else if (up) { paint = mix(paint, grassy ? V3{0.07f, 0.13f, 0.03f} : V3{0.07f, 0.06f, 0.045f}, std::min(1.0f, std::max(0.0f, 0.35f + 0.5f * ripple({x, y, 0})) + (grassy ? 0.2f : 0.0f))); }
			if (skin != Skin::Cave) { quad(m, lift(x, y), lift(x + sx, y), lift(x + sx, y + sy), lift(x, y + sy), out, paint); }
			if (skin == Skin::Cave && up && d() < 0.3f) { const float s = d(0.04f, 0.13f); block(m, d, {x + d(0, sx), y + d(0, sy), z + s * 0.3f}, {s, s * 0.7f, s * 0.5f}, d(0, Tau), colour * 1.1f, 0.15f); }
			if (up && grassy && d() < 0.6f) { for (int g = 0; g < 7; ++g) { const V3 at{x + d(0, sx), y + d(0, sy), z}; leaf(m, at, unit(V3{d(-0.5f, 0.5f), d(-0.5f, 0.5f), 1}), {0, 0, 1}, d(0.15f, 0.4f), 0.05f, {0.09f, 0.17f * d(0.8f, 1.2f), 0.035f}); } }
		}
	}
}
void hull(Built& b, V3 low, V3 high, bool rock = false)
{
	const Box box{{std::min(low.x, high.x), std::min(low.y, high.y), std::min(low.z, high.z)}, {std::max(low.x, high.x), std::max(low.y, high.y), std::max(low.z, high.z)}, rock};
	if (box.high.x - box.low.x > 0.01f && box.high.y - box.low.y > 0.01f && box.high.z - box.low.z > 0.01f) { b.hull.push_back(box); }
}
/** Something a body cannot walk through. */
void solid(Built& b, V3 foot, float rx, float ry, float tall) { hull(b, {foot.x - rx, foot.y - ry, foot.z}, {foot.x + rx, foot.y + ry, foot.z + tall}); }
void heap(Mesh& m, Dice& d, V3 at, float wide, float tall, int many, V3 colour)
{
	for (int i = 0; i < many; ++i)
	{
		const float r = std::sqrt(d()), a = d(0, Tau), s = d(0.12f, 0.34f);
		block(m, d, at + V3{std::cos(a) * r * wide, std::sin(a) * r * wide, tall * (1 - r) * d(0.3f, 1.0f) + s * 0.4f}, {s, s * d(0.6f, 1), s * d(0.5f, 0.9f)}, d(0, Tau), colour * d(0.7f, 1.2f), 0.12f, unit(any(d) * 0.5f + V3{0, 0, 1}));
	}
}
void bones(Mesh& m, Dice& d, V3 at, float wide, int many)
{
	for (int i = 0; i < many; ++i)
	{
		const V3 p = at + round(d(0, Tau), std::sqrt(d()) * wide, 0.05f), way = round(d(0, Tau), d(0.1f, 0.3f), d(0, 0.06f));
		limb(m, p - way, p + way, 0.025f, 0.02f, 4, bone * d(0.7f, 1.1f), {0, 0, 0.02f});
		if (i % 6 == 0) { blob(m, d, p + V3{0.1f, 0, 0.08f}, {0.11f, 0.09f, 0.1f}, 4, 6, bone, 0.05f); }
	}
}
void shrooms(Built& b, Dice& d, V3 at, int many, int hall, bool lamp)  // the pale shining things that grow where no light comes
{
	for (int i = 0; i < many; ++i)
	{
		const V3 p = at + round(d(0, Tau), d(0, 0.45f));
		const float s = d(0.05f, 0.14f), t = d(0.06f, 0.26f);
		limb(b.stone, p, p + V3{0, 0, t}, s * 0.22f, s * 0.18f, 4, {0.3f, 0.33f, 0.28f});
		blob(b.glow, d, p + V3{0, 0, t}, {s, s, s * 0.55f}, 3, 6, spore * d(0.5f, 1.1f), 0.05f, 1);
	}
	if (lamp) { b.lamps.push_back({at + V3{0, 0, 0.6f}, {0.2f, 0.95f, 0.72f}, 1, hall}); }
}
void candles(Built& b, Dice& d, V3 at, int many, int hall)
{
	for (int i = 0; i < many; ++i) { const V3 p = at + round(Tau * f(i) / f(many), 0.16f); const float t = d(0.08f, 0.22f); limb(b.stone, p, p + V3{0, 0, t}, 0.03f, 0.028f, 5, {0.6f, 0.55f, 0.42f}); blob(b.glow, d, p + V3{0, 0, t + 0.05f}, {0.018f, 0.018f, 0.045f}, 3, 4, {1, 0.75f, 0.35f}, 0.02f, 1.2f); }
	b.lamps.push_back({at + V3{0, 0, 0.45f}, {1, 0.62f, 0.3f}, 0.8f, hall});
}
void pillar(Built& b, Dice& d, V3 at, float r, float tall, V3 colour, bool broken)
{
	const float t = broken ? tall * d(0.3f, 0.6f) : tall;
	block(b.stone, d, at + V3{0, 0, 0.15f}, {r * 1.5f, r * 1.5f, 0.15f}, 0, colour, 0.02f);
	for (float z = 0.3f; z < t - 0.05f; z += 0.55f) { const float s = std::min(t, z + 0.53f); limb(b.stone, at + V3{0, 0, z}, at + V3{0, 0, s}, r, r * 0.98f, 9, colour * d(0.85f, 1.1f)); }
	if (broken) { heap(b.stone, d, at + round(d(0, Tau), 0.7f), 0.5f, 0.3f, 6, colour); }
	else { block(b.stone, d, at + V3{0, 0, tall - 0.14f}, {r * 1.55f, r * 1.55f, 0.14f}, 0, colour, 0.02f); }
	solid(b, at, r, r, t);
}
void table(Built& b, Dice& d, V3 at, float turn, float l, float w, float tall)
{
	block(b.stone, d, at + V3{0, 0, tall}, {l, w, 0.05f}, turn, oak * 1.6f, 0.02f);
	const V3 a = round(turn, l * 0.85f), s = round(turn + Tau / 4, w * 0.8f);
	for (int i = 0; i < 4; ++i) { const V3 p = at + a * (i & 1 ? 1.0f : -1.0f) + s * (i & 2 ? 1.0f : -1.0f); limb(b.stone, p, p + V3{0, 0, tall}, 0.05f, 0.045f, 4, oak * 1.2f); }
	const float r = std::max(l, w); solid(b, at, std::fabs(std::cos(turn)) * l + std::fabs(std::sin(turn)) * w, std::fabs(std::sin(turn)) * l + std::fabs(std::cos(turn)) * w, tall + (r > 0 ? 0.05f : 0));
}
void chest(Built& b, Dice& d, V3 at, float turn) { block(b.stone, d, at + V3{0, 0, 0.25f}, {0.42f, 0.26f, 0.25f}, turn, oak * 1.5f, 0.02f); for (float s : {-0.3f, 0.0f, 0.3f}) { block(b.stone, d, at + round(turn, s, 0.26f), {0.03f, 0.275f, 0.27f}, turn, iron, 0.01f); } solid(b, at, 0.4f, 0.4f, 0.5f); }
void cask(Built& b, Dice& d, V3 at, bool tipped)
{
	const V3 way = tipped ? round(d(0, Tau), 1) : V3{0, 0, 1}, mid = at + V3{0, 0, tipped ? 0.32f : 0.42f};
	limb(b.stone, mid - way * 0.42f, mid, 0.25f, 0.33f, 9, oak * 1.5f); limb(b.stone, mid, mid + way * 0.42f, 0.33f, 0.25f, 9, oak * 1.5f);
	for (float s : {-0.25f, 0.25f}) { limb(b.stone, mid + way * (s - 0.03f), mid + way * (s + 0.03f), 0.325f, 0.325f, 9, iron); }
	blob(b.stone, d, mid + way * 0.4f, {0.24f, 0.24f, tipped ? 0.24f : 0.03f}, 3, 8, oak, 0.01f); solid(b, at, 0.35f, 0.35f, 0.85f);
}
void slab(Built& b, Dice& d, V3 at, float turn, V3 colour, bool lid)  // a tomb
{
	block(b.stone, d, at + V3{0, 0, 0.35f}, {1.05f, 0.45f, 0.35f}, turn, colour, 0.03f);
	block(b.stone, d, at + V3{0, 0, 0.77f} + round(turn + Tau / 4, lid ? 0.0f : 0.25f), {1.14f, 0.52f, 0.07f}, turn + (lid ? 0.0f : 0.14f), colour * 1.25f, 0.03f);
	const float c = std::fabs(std::cos(turn)), s = std::fabs(std::sin(turn)); solid(b, at, c * 1.1f + s * 0.5f, s * 1.1f + c * 0.5f, 0.85f);
}
void stalk(Built& b, Dice& d, V3 at, float tall, float r, V3 colour, bool hangs)  // a stalagmite, or what hangs over it
{
	V3 from = at; float wide = r;
	for (int k = 0; k < 4; ++k) { const V3 to = at + V3{d(-0.05f, 0.05f), d(-0.05f, 0.05f), (hangs ? -1.0f : 1.0f) * tall * f(k + 1) / 4}; const float next = k == 3 ? 0.01f : wide * d(0.55f, 0.8f); limb(b.stone, from, to, wide, next, 7, colour * d(0.9f, 1.2f)); from = to; wide = next; }
	if (!hangs) { solid(b, at, r * 0.7f, r * 0.7f, tall * 0.8f); }
}

// ---------------------------------------------------------------- what each kind of hall has in it

void furnish(Built& b, Dice& d, const Hall& hall, const Chamber& c, int number, MarkKind kind, V3 stone, std::array<bool, 4> taken)
{
	const float hx = c.w / 2, hy = c.h / 2;
	// Corners, in the order south-east, north-west, north-east, south-west. Steps may already fill the first or the second.
	static const float side[4][2] = {{1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
	std::vector<int> corners; for (int q = 0; q < 4; ++q) { if (!taken[ix(q)]) { corners.push_back(q); } }
	auto corner = [&](size_t n, float in = 0.75f) { const int q = corners[n % corners.size()]; return c.middle() + V3{side[q][0] * std::max(0.3f, hx - in), side[q][1] * std::max(0.3f, hy - in), 0}; };
	auto quarter = [&](int q, float u) { return c.middle() + V3{side[q][0] * hx * u, side[q][1] * hy * u, 0}; };
	const bool wide = c.w > 4.6f && c.h > 4.6f;
	switch (hall.kind)
	{
	case K::Gate: case K::Gatehouse: case K::Porch:
		for (size_t n = 0; n < 2; ++n) { pillar(b, d, corner(n, 0.7f), 0.26f, 3.1f, stone * 1.15f, n == 1); }
		heap(b.stone, d, corner(2), 0.7f, 0.5f, 14, stone); solid(b, corner(2), 0.5f, 0.5f, 0.6f);
		break;
	case K::Street:
		heap(b.stone, d, corner(0), 0.9f, 0.7f, 20, stone); solid(b, corner(0), 0.6f, 0.6f, 0.8f); cask(b, d, corner(1), true);
		{ const V3 p = corner(2, 0.9f); limb(b.stone, p, p + V3{0.1f, 0, 2.2f}, 0.07f, 0.06f, 5, oak); block(b.stone, d, p + V3{0.45f, 0, 2.0f}, {0.42f, 0.04f, 0.2f}, 0.1f, oak * 1.5f, 0.05f, unit({0.25f, 0, 1})); }
		break;
	case K::Cottage: case K::Cellar: case K::Barn: case K::Store:
		if (hall.kind == K::Cottage)
		{
			table(b, d, corner(0, 1.1f), d(0, 0.5f), 0.7f, 0.45f, 0.75f); const V3 p = corner(1, 1.05f); block(b.stone, d, p + V3{0, 0, 0.3f}, {0.95f, 0.48f, 0.1f}, 0, oak * 1.4f, 0.03f); block(b.stone, d, p + V3{0, 0, 0.43f}, {0.85f, 0.42f, 0.05f}, 0, {0.25f, 0.18f, 0.12f}, 0.05f); solid(b, p, 0.95f, 0.48f, 0.5f);
			const V3 g = corner(2, 0.6f); block(b.stone, d, g + V3{0, 0, 0.6f}, {0.55f, 0.55f, 0.6f}, 0, stone, 0.03f); block(b.stone, d, g + V3{0, 0, 1.9f}, {0.35f, 0.35f, 0.8f}, 0, stone * 0.8f, 0.05f); solid(b, g, 0.55f, 0.55f, 2.6f);
		}
		else
		{
			cask(b, d, corner(0), false); cask(b, d, corner(0) + V3{corner(0).x > c.middle().x ? -0.75f : 0.75f, 0, 0}, false); cask(b, d, corner(1), true); chest(b, d, corner(2), d(-0.3f, 0.3f));
			if (hall.kind == K::Barn) { for (int i = 0; i < 90; ++i) { leaf(b.stone, corner(3, 1.2f) + round(d(0, Tau), d(0, 1.1f), d(0, 0.4f)), unit(any(d) + V3{0, 0, 0.3f}), {0, 0, 1}, 0.5f, 0.05f, V3{0.38f, 0.28f, 0.1f} * d(0.7f, 1.1f)); } }
		}
		break;
	case K::Forge:
		{ const V3 p = corner(0, 0.95f); block(b.stone, d, p + V3{0, 0, 0.45f}, {0.75f, 0.75f, 0.45f}, 0, stone * 0.8f, 0.04f); heap(b.stone, d, p + V3{0, 0, 0.85f}, 0.5f, 0.15f, 14, soot); block(b.stone, d, p + V3{0, 0, 2.3f}, {0.5f, 0.5f, 0.9f}, 0, stone * 0.6f, 0.06f); solid(b, p, 0.75f, 0.75f, 3.1f); }
		{ const V3 p = corner(1, 1.3f); limb(b.stone, p, p + V3{0, 0, 0.55f}, 0.28f, 0.25f, 8, oak * 1.3f); block(b.stone, d, p + V3{0, 0, 0.62f}, {0.16f, 0.1f, 0.09f}, 0.4f, iron, 0.02f); block(b.stone, d, p + V3{0, 0, 0.77f}, {0.34f, 0.12f, 0.08f}, 0.4f, iron * 1.4f, 0.02f); solid(b, p, 0.3f, 0.3f, 0.85f); }
		cask(b, d, corner(2), false);
		break;
	case K::Temple: case K::Chapel: case K::Nave: case K::Shrine: case K::GreatHall:
		if (wide) { for (int q = 0; q < 4; ++q) { if (!taken[ix(q)]) { pillar(b, d, quarter(q, 0.56f), 0.3f, c.tall, stone * 1.1f, c.sky && q != 0); } } }
		if (hall.kind == K::GreatHall) { table(b, d, corner(0, 1.5f), 0, std::min(1.7f, hx * 0.45f), 0.5f, 0.78f); const V3 p = corner(1, 1.0f); heap(b.stone, d, p, 0.7f, 0.3f, 12, oak * 1.3f); }
		else
		{
			// The altar stands in a corner of its own, for there may be a doorway in the middle of any wall.
			const V3 p = corner(hall.kind == K::Shrine ? 0 : 1, 1.0f); block(b.stone, d, p + V3{0, 0, 0.12f}, {0.9f, 0.8f, 0.12f}, 0, stone, 0.03f); block(b.stone, d, p + V3{0, 0, 0.6f}, {0.62f, 0.42f, 0.4f}, 0, stone * 1.2f, 0.03f); solid(b, p, 0.85f, 0.75f, 1.0f);
			if (!c.sky) { candles(b, d, p + V3{0, 0, 1.0f}, hall.kind == K::Shrine ? 7 : 3, number); }
		}
		break;
	case K::Crypt: case K::Tomb: case K::Graves: case K::Ossuary:
		if (hall.kind == K::Tomb) { slab(b, d, quarter(corners[0], 0.5f), 0, stone * 1.4f, false); candles(b, d, corner(0, 0.5f), 5, number); }
		for (size_t n = hall.kind == K::Tomb ? 1 : 0; n < corners.size() && n < (hall.kind == K::Tomb ? 2u : 3u); ++n) { if (hall.kind == K::Ossuary) { bones(b.stone, d, corner(n, 0.8f), 0.6f, 46); heap(b.stone, d, corner(n, 0.5f), 0.4f, 0.5f, 7, bone * 0.8f); } else { slab(b, d, corner(n, 1.25f), 0, stone * 1.1f, n != 1); } }
		bones(b.stone, d, corner(1, 1.9f), 0.5f, 12);
		break;
	case K::Mound: case K::Ring:
		for (int i = 0, many = hall.kind == K::Ring ? 12 : 6; i < many; ++i)
		{
			const float a = Tau * (f(i) + 0.5f) / f(many); const V3 p = c.middle() + V3{std::cos(a) * (hx - 0.75f), std::sin(a) * (hy - 0.75f), 0};
			if (std::min(std::fabs(p.x - c.middle().x), std::fabs(p.y - c.middle().y)) < 1.25f) { continue; }
			const float t = d(1.4f, 2.5f); block(b.stone, d, p + V3{0, 0, t / 2}, {0.16f, 0.36f, t / 2}, a, stone * 1.2f, 0.1f, unit(V3{d(-0.1f, 0.1f), d(-0.1f, 0.1f), 1})); solid(b, p, 0.3f, 0.3f, t);
			if (hall.kind == K::Ring) { limb(b.glow, p + round(a + Tau / 2, 0.19f, t * 0.35f), p + round(a + Tau / 2, 0.19f, t * 0.7f), 0.012f, 0.012f, 4, V3{0.4f, 0.6f, 1.0f} * 0.5f); }
		}
		if (hall.kind == K::Ring) { block(b.stone, d, c.middle() + V3{0, 0, 0.06f}, {0.8f, 0.8f, 0.06f}, 0.78f, stone * 1.3f, 0.05f); b.lamps.push_back({c.middle() + V3{0, 0, 2.2f}, {0.45f, 0.62f, 1.0f}, 0.8f, number}); }
		break;
	case K::Yard: case K::Cloister:
		for (int q = 0; q < 4; ++q) { if (!taken[ix(q)]) { pillar(b, d, quarter(q, 0.7f), 0.2f, 2.9f, stone * 1.1f, q == 2); } }
		{ const V3 p = quarter(corners[0], 0.35f); for (int i = 0; i < 9; ++i) { const float a = Tau * f(i) / 9; block(b.stone, d, p + round(a, 0.62f, 0.35f), {0.13f, 0.23f, 0.35f}, a, stone, 0.05f); } blob(b.stone, d, p + V3{0, 0, 0.3f}, {0.5f, 0.5f, 0.05f}, 3, 8, {0.02f, 0.03f, 0.035f}, 0.01f); solid(b, p, 0.7f, 0.7f, 0.75f); }
		break;
	case K::Barracks:
		for (size_t n = 0; n < corners.size() && n < 3; ++n) { const V3 p = corner(n, 1.05f); for (float z : {0.4f, 1.5f}) { block(b.stone, d, p + V3{0, 0, z}, {0.95f, 0.42f, 0.06f}, 0, oak * 1.5f, 0.03f); } for (int i = 0; i < 4; ++i) { const V3 q = p + V3{i & 1 ? 0.92f : -0.92f, i & 2 ? 0.4f : -0.4f, 0}; limb(b.stone, q, q + V3{0, 0, 1.9f}, 0.05f, 0.05f, 4, oak * 1.1f); } solid(b, p, 0.98f, 0.45f, 1.9f); }
		break;
	case K::Armoury:
		for (size_t n = 0; n < 2; ++n)
		{
			const V3 p = corner(n, 0.9f); table(b, d, p, 0, 0.8f, 0.25f, 1.0f);
			for (int i = 0; i < 5; ++i) { const V3 q = p + V3{f(i) * 0.3f - 0.6f, -0.1f, 0.05f}; limb(b.stone, q, q + V3{d(-0.08f, 0.08f), 0.28f, 1.9f}, 0.022f, 0.02f, 5, oak * 1.6f); blob(b.stone, d, q + V3{0, 0.28f, 2.0f}, {0.04f, 0.015f, 0.14f}, 3, 4, iron * 3, 0.02f); }
		}
		chest(b, d, corner(2), 0.2f);
		break;
	case K::Cells:
		for (size_t n = 0; n < corners.size() && n < 3; ++n)
		{
			const V3 p = corner(n, 0.9f); const float s = p.y > c.middle().y ? -1.0f : 1.0f;
			for (int i = 0; i < 9; ++i) { const V3 q = p + V3{f(i) * 0.22f - 0.88f, s * 0.85f, 0}; limb(b.stone, q, q + V3{0, 0, 2.2f}, 0.022f, 0.022f, 4, iron * 1.8f); } for (float z : {0.15f, 1.2f, 2.15f}) { limb(b.stone, p + V3{-0.9f, s * 0.85f, z}, p + V3{0.9f, s * 0.85f, z}, 0.03f, 0.03f, 4, iron * 1.8f); }
			hull(b, p + V3{-0.9f, s * 0.8f, 0}, p + V3{0.9f, s * 0.9f, 2.3f}); bones(b.stone, d, p, 0.4f, n == 1 ? 14 : 3);
		}
		break;
	case K::Shaft: case K::Gallery:
		for (float u : {-0.6f, 0.6f})
		{
			const bool along = c.w >= c.h; const V3 mid = c.middle() + (along ? V3{u * hx, 0, 0} : V3{0, u * hy, 0}), s = along ? V3{0, hy - 0.25f, 0} : V3{hx - 0.25f, 0, 0};
			for (float e : {-1.0f, 1.0f}) { limb(b.stone, mid + s * e, mid + s * e + V3{0, 0, c.tall - 0.35f}, 0.1f, 0.09f, 6, oak * 1.5f); solid(b, mid + s * e, 0.1f, 0.1f, 2.4f); }
			limb(b.stone, mid - s * 1.06f + V3{0, 0, c.tall - 0.35f}, mid + s * 1.06f + V3{0, 0, c.tall - 0.35f}, 0.1f, 0.1f, 6, oak * 1.5f);
		}
		heap(b.stone, d, corner(0, 0.7f), 0.5f, 0.4f, 12, stone); for (int i = 0; i < 9; ++i) { blob(b.stone, d, corner(1, 0.35f) + V3{d(-0.3f, 0.3f), d(-0.3f, 0.3f), d(0.5f, 2.2f)}, V3{0.09f, 0.09f, 0.07f} * d(0.5f, 1.3f), 3, 5, {0.3f, 0.17f, 0.07f}, 0.2f); }
		break;
	case K::Mouth: case K::Tunnel: case K::Cavern: case K::Pool: case K::Bones: case K::Den: case K::Hoard:
		for (size_t n = 0; n < corners.size(); ++n) { const V3 p = corner(n, d(0.5f, 0.9f)); stalk(b, d, p, d(0.8f, c.tall * 0.55f), d(0.22f, 0.4f), stone * 1.3f, false); stalk(b, d, p + V3{d(-0.9f, 0.9f), d(-0.3f, 0.3f), 0}, d(0.3f, 0.8f), 0.16f, stone * 1.2f, false); if (!c.sky) { stalk(b, d, p + V3{0.3f, -0.2f, c.tall}, d(0.5f, 1.3f), 0.2f, stone * 1.2f, true); } }
		if (hall.kind == K::Pool)
		{
			const V3 p = c.middle(); const float rx = hx * 0.5f, ry = hy * 0.5f;
			for (int s = 0; s < 4; ++s)  // in each quarter, so that the ways across stay dry
			{
				if (taken[ix(s)]) { continue; }
				const V3 q = quarter(s, 0.52f); const int32_t mid = put(b.water, q + V3{0, 0, 0.05f}, {0, 0, 1}, {1, 1, 1}); const int32_t first = mid + 1;
				for (int i = 0; i < 14; ++i) { const float a = Tau * f(i) / 14, r = 0.72f + 0.1f * std::sin(a * 3 + f(s)); put(b.water, q + V3{std::cos(a) * rx * r, std::sin(a) * ry * r, 0.05f}, {0, 0, 1}, {1, 1, 1}); block(b.stone, d, q + V3{std::cos(a) * rx * r, std::sin(a) * ry * r, 0.05f}, {0.18f, 0.24f, 0.09f}, a, stone * 1.1f, 0.15f); }
				for (int i = 0; i < 14; ++i) { face(b.water, mid, first + i, first + (i + 1) % 14); }
			}
			shrooms(b, d, p + V3{hx * 0.2f, hy * 0.2f, 0}, 9, number, true);
		}
		if (hall.kind == K::Bones || hall.kind == K::Den) { bones(b.stone, d, c.middle(), std::min(hx, hy) * 0.8f, hall.kind == K::Bones ? 110 : 45); }
		if (hall.kind == K::Den) { for (int i = 0; i < 90; ++i) { const float a = d(0, Tau); leaf(b.stone, corner(0, 1.6f) + round(a, d(0.5f, 1.3f), d(0, 0.25f)), unit(round(a + 1.5f, 1, 0.25f)), {0, 0, 1}, 0.6f, 0.07f, V3{0.2f, 0.15f, 0.07f} * d(0.6f, 1.1f)); } }
		if (hall.kind == K::Hoard) { const V3 p = corner(0, 1.2f); for (int i = 0; i < 150; ++i) { const float r = std::sqrt(d()); const V3 q = p + round(d(0, Tau), r * 0.9f, 0.35f * (1 - r) + 0.02f); blob(b.stone, d, q, {0.045f, 0.045f, 0.012f}, 2, 5, gilt * d(0.7f, 1.3f), 0.02f); } chest(b, d, corner(1, 1.0f), 0.5f); }
		break;
	default:  // a passage, or a room that was meant to stay unfound
		if (hall.kind == K::Secret) { chest(b, d, corner(0), 0.3f); table(b, d, corner(1, 0.9f), 0, 0.5f, 0.35f, 0.75f); candles(b, d, corner(1, 0.9f) + V3{0, 0, 0.8f}, 1, number); }
		else { heap(b.stone, d, corner(0, 0.45f), 0.35f, 0.3f, 7, stone); bones(b.stone, d, corner(1, 0.5f), 0.3f, 6); }
		break;
	}
	if (hall.trap == TrapKind::Stones && hall.sprung) { heap(b.stone, d, quarter(corners[0], 0.3f), 0.9f, 0.6f, 24, stone); }
	if (hall.trap == TrapKind::Floor && (hall.sprung || hall.trapSeen)) { const V3 p = quarter(corners[0], 0.3f); blob(b.stone, d, p + V3{0, 0, 0.01f}, {0.7f, 0.55f, 0.015f}, 3, 9, {0.004f, 0.004f, 0.004f}, 0.15f); for (int i = 0; i < 7; ++i) { const float a = Tau * f(i) / 7; block(b.stone, d, p + round(a, 0.68f, 0.05f), {0.28f, 0.08f, 0.02f}, a, oak * 1.3f, 0.06f, unit(round(a, -0.35f, 1))); } }
	if (hall.trap == TrapKind::Bolt && hall.trapSeen) { limb(b.stone, c.middle() + V3{-hx, 0.9f, 0.14f}, c.middle() + V3{hx, 0.9f, 0.14f}, 0.006f, 0.006f, 4, iron * 2); }
	// Where no daylight comes, something else often does.
	if (!c.sky && hall.kind != K::Pool && (number % 2 == 0 || skinOf(hall.kind) == Skin::Cave)) { shrooms(b, d, corner(corners.size() - 1, 0.4f), 8, number, true); }
	if (c.sky)
	{
		const Front w = sideOf(c, static_cast<int>(d.next() % 4));
		for (int i = 0; i < 130; ++i) { const float a = d(0, 1), x = w.wide * (0.1f + 0.28f * a + 0.1f * d()), z = d(0, 3.4f) * (1 - a * 0.5f); leaf(b.stone, w.at(x, z, 0.1f), unit(w.across * d(-1, 1) + V3{0, 0, -1}), unit(w.out + V3{0, 0, 0.4f}), d(0.12f, 0.22f), 0.13f, V3{0.08f, 0.15f, 0.04f} * d(0.6f, 1.3f)); }
	}
	(void)kind;
}
}  // namespace

// ---------------------------------------------------------------- where everything is

int Plan::hallAt(V3 p) const
{
	for (size_t i = 0; i < halls.size(); ++i) { const Chamber& c = halls[i]; if (p.x >= c.x && p.x <= c.x + c.w && p.y >= c.y && p.y <= c.y + c.h && p.z > c.floor - 1.5f && p.z < c.floor + Drop - 1.6f) { return static_cast<int>(i); } }
	return -1;
}

Plan plan(const Delve& delve)
{
	Plan out;
	for (const Hall& h : delve.halls)
	{
		Chamber c; c.w = h.w; c.h = h.h; c.floor = f(h.level) * Drop; c.sky = h.level == 0 && open(h.kind); c.tall = tallOf(h.kind);
		// The halls stand a little out of line, but never so far that two neighbours cannot share a straight passage.
		auto off = [](float at, int slot, float size) { return std::min(0.5f, std::max(-0.5f, (at - f(slot) * 10 - (10 - size) / 2) * 0.3f)); };
		c.x = f(h.gx) * Pitch + (Pitch - h.w) / 2 + off(h.x, h.gx, h.w); c.y = f(h.gy) * Pitch + (Pitch - h.h) / 2 + off(h.y, h.gy, h.h); out.halls.push_back(c);
	}
	for (size_t i = 0; i < delve.gaps.size(); ++i)
	{
		const Gap& g = delve.gaps[i]; if (g.kind != GapKind::Stair) { continue; }
		const bool down = delve.halls[ix(g.a)].level > delve.halls[ix(g.b)].level; Steps s; s.upper = down ? g.a : g.b; s.lower = down ? g.b : g.a; s.gap = static_cast<int>(i);
		const Chamber &u = out.halls[ix(s.upper)], &l = out.halls[ix(s.lower)];
		const float way = delve.halls[ix(s.upper)].level % 2 == 0 ? 1.0f : -1.0f;  // the next flight down starts in the opposite corner
		const float x0 = std::max(u.x, l.x), x1 = std::min(u.x + u.w, l.x + l.w), y0 = std::max(u.y, l.y), y1 = std::min(u.y + u.h, l.y + l.h);
		const float px = way > 0 ? x1 - 0.68f : x0 + 0.68f, py = way > 0 ? y1 - 0.9f : y0 + 0.9f;
		s.top = {px, py, u.floor}; s.foot = {px, py, l.floor}; 
		// Beside them or before them, whichever is nearer to the middle of the room.
		auto stand = [&](const Chamber& c) { const V3 before{px, py - way * 1.35f, c.floor}, beside{px - way * 1.1f, py, c.floor}, m = c.middle(); return std::hypot(before.x - m.x, before.y - m.y) < std::hypot(beside.x - m.x, beside.y - m.y) ? before : beside; };
		s.above = stand(u); s.below = stand(l); out.steps.push_back(s);
	}
	if (!out.halls.empty()) { const Chamber& c = out.halls[0]; out.door = {c.x + c.w / 2, c.y + 0.9f, c.floor}; }
	return out;
}

V3 relicSpot(const Plan& p, const Delve& delve, int relic)
{
	const Relic& q = delve.relics[ix(relic)]; const Chamber& c = p.halls[ix(q.hall)];
	int nth = 0; for (int i = 0; i < relic; ++i) { nth += delve.relics[ix(i)].hall == q.hall; }
	if (q.kind == RelicKind::Stone) { return {c.x + c.w / 2 + std::min(1.35f, c.w / 2 - 0.35f), c.y + 0.32f, c.floor}; }
	static const float at[6][2] = {{0.42f, -0.3f}, {-0.4f, 0.34f}, {0.3f, 0.4f}, {-0.3f, -0.42f}, {0, 0.18f}, {0.1f, -0.2f}};
	return c.middle() + V3{at[nth % 6][0] * c.w / 2, at[nth % 6][1] * c.h / 2, 0};
}

// ---------------------------------------------------------------- the walls

Built build(const Delve& delve, MarkKind kind, uint32_t seed)
{
	Built b; const Plan p = plan(delve); const int n = static_cast<int>(p.halls.size());
	std::vector<std::array<std::vector<Hole>, 4>> holes(ix(n));
	Dice d(seed + 31);
	for (size_t i = 0; i < delve.gaps.size(); ++i)
	{
		const Gap& g = delve.gaps[i]; if (g.kind == GapKind::Stair || (g.kind == GapKind::Hidden && g.shut)) { continue; }
		int a = g.a, e = g.b; const Hall *ha = &delve.halls[ix(a)], *he = &delve.halls[ix(e)];
		if (ha->gx > he->gx || ha->gy > he->gy) { std::swap(a, e); std::swap(ha, he); }
		const Chamber &ca = p.halls[ix(a)], &ce = p.halls[ix(e)]; const bool east = he->gx > ha->gx;
		const float mid = east ? (ca.middle().y + ce.middle().y) / 2 : (ca.middle().x + ce.middle().x) / 2;  // never more than half a metre from the middle of either wall
		holes[ix(a)][east ? 1 : 2].push_back({mid - (east ? ca.y : ca.x), static_cast<int>(i)}); holes[ix(e)][east ? 3 : 0].push_back({mid - (east ? ce.y : ce.x), static_cast<int>(i)});
		// The passage between them.
		Chamber lane; lane.floor = ca.floor; lane.sky = ca.sky && ce.sky; lane.tall = lane.sky ? 3.5f : Lintel + 0.15f;
		if (east) { lane.x = ca.x + ca.w; lane.w = ce.x - lane.x; lane.y = mid - Lane; lane.h = Lane * 2; } else { lane.y = ca.y + ca.h; lane.h = ce.y - lane.y; lane.x = mid - Lane; lane.w = Lane * 2; }
		const Skin skin = skinOf(he->kind); const V3 stone = stoneOf(kind, he->kind, f(he->level));
		for (int s = east ? 0 : 1; s < 4; s += 2) { const Front w = sideOf(lane, s); fill(b.stone, d, w, 0, 0, w.wide, lane.sky ? 4.6f : lane.tall, skin, stone * 0.9f, lane.sky); hull(b, w.at(0, -0.3f, -0.02f), w.at(w.wide, lane.sky ? 3.3f : lane.tall, -0.4f), true); if (lane.sky) { hull(b, w.at(0, 3.3f, -0.02f), w.at(w.wide, 6, -0.4f)); } }
		sheet(b.stone, d, lane, lane.floor, true, skin, stone * 0.8f, nullptr, lane.sky); hull(b, {lane.x, lane.y, lane.floor - 0.4f}, {lane.x + lane.w, lane.y + lane.h, lane.floor}, true);
		if (!lane.sky) { sheet(b.stone, d, lane, lane.floor + lane.tall, false, skin, stone * 0.6f, nullptr, false); hull(b, {lane.x - 0.3f, lane.y - 0.3f, lane.floor + lane.tall + 0.02f}, {lane.x + lane.w + 0.3f, lane.y + lane.h + 0.3f, lane.floor + lane.tall + 0.3f}, !(ca.sky || ce.sky)); if (ca.sky || ce.sky) { hull(b, {lane.x, lane.y, lane.floor + lane.tall + 0.02f}, {lane.x + lane.w, lane.y + lane.h, lane.floor + lane.tall + 0.3f}, true); } }
		if (!g.shut) { if (g.kind == GapKind::Rubble) { const V3 m = lane.middle(), s = east ? V3{0, Lane * 0.85f, 0} : V3{Lane * 0.85f, 0, 0}; heap(b.stone, d, m + s, 0.3f, 0.5f, 9, stone); heap(b.stone, d, m - s, 0.3f, 0.7f, 9, stone); } continue; }
		const V3 m = lane.middle();
		if (g.kind == GapKind::Rubble)
		{
			for (int k = 0; k < 46; ++k) { const float up = d(0, 1), t = Lintel * up; const V3 q = m + (east ? V3{d(-1, 1) * (1.1f - up * 0.8f), d(-Lane, Lane), t} : V3{d(-Lane, Lane), d(-1, 1) * (1.1f - up * 0.8f), t}); const float s = d(0.2f, 0.42f); block(b.stone, d, q, {s, s * 0.8f, s * 0.7f}, d(0, Tau), stone * d(0.8f, 1.2f), 0.14f, unit(any(d) * 0.6f + V3{0, 0, 1})); }
			limb(b.stone, m + (east ? V3{-1.0f, -0.5f, 0.3f} : V3{-0.5f, -1.0f, 0.3f}), m + (east ? V3{0.2f, 0.5f, 2.1f} : V3{0.5f, 0.2f, 2.1f}), 0.1f, 0.09f, 6, oak * 1.4f);
		}
		else
		{
			// Oak, bound with iron, and still shut.
			const V3 across = east ? V3{0, 1, 0} : V3{1, 0, 0}, thick = east ? V3{1, 0, 0} : V3{0, 1, 0};
			for (int k = 0; k < 5; ++k) { const V3 q = m + across * ((f(k) - 2) * Lane * 0.4f) + V3{0, 0, lane.tall / 2}; block(b.stone, d, q, east ? V3{0.06f, Lane * 0.195f, lane.tall / 2} : V3{Lane * 0.195f, 0.06f, lane.tall / 2}, 0, oak * 1.7f, 0.01f); }
			for (float z : {0.45f, 1.25f, 2.05f}) { block(b.stone, d, m + V3{0, 0, z}, east ? V3{0.085f, Lane, 0.05f} : V3{Lane, 0.085f, 0.05f}, 0, iron * 1.5f, 0.01f); }
			for (float s : {-1.0f, 1.0f}) { block(b.stone, d, m + across * (Lane * 0.6f) + thick * (s * 0.09f) + V3{0, 0, 1.05f}, {0.07f, 0.07f, 0.1f}, 0, iron * 2.2f, 0.02f); }
		}
		hull(b, m + (east ? V3{-0.35f, -Lane, 0} : V3{-Lane, -0.35f, 0}), m + (east ? V3{0.35f, Lane, 2.6f} : V3{Lane, 0.35f, 2.6f}));
	}
	for (int i = 0; i < n; ++i)
	{
		const Hall& h = delve.halls[ix(i)]; const Chamber& c = p.halls[ix(i)]; const Skin skin = skinOf(h.kind); const V3 stone = stoneOf(kind, h.kind, f(h.level));
		Dice own(seed * 7 + static_cast<uint32_t>(i) * 101 + h.look);
		const V3 *pit = nullptr, *up = nullptr; std::array<bool, 4> taken{};
		for (const Steps& s : p.steps) { if (s.upper == i) { pit = &s.top; } if (s.lower == i) { up = &s.foot; } if (s.upper == i || s.lower == i) { taken[delve.halls[ix(s.upper)].level % 2 == 0 ? 0 : 1] = true; } }
		const float high = c.sky ? 5.0f : c.tall;
		// Solid rock behind the stones, which also keeps the daylight out. Where the top of a wall has fallen away nothing may be seen there.
		auto wall = [&](const Front& w, float a, float low, float e) { const float top = c.sky ? 3.25f : high + 0.3f; hull(b, w.at(a, low, -0.02f), w.at(e, top, -0.4f), true); if (c.sky) { hull(b, w.at(a, top, -0.02f), w.at(e, high + 1, -0.4f)); } };
		for (int s = 0; s < 4; ++s)
		{
			const Front w = sideOf(c, s); std::vector<Hole> cut = holes[ix(i)][ix(s)];
			if (i == 0 && s == 0) { cut.push_back({c.w / 2, -1}); }  // the way in
			std::sort(cut.begin(), cut.end(), [](const Hole& q, const Hole& r) { return q.mid < r.mid; });
			float from = 0;
			for (const Hole& q : cut)
			{
				const float l = std::max(from, q.mid - Lane), r = std::min(w.wide, q.mid + Lane);
				fill(b.stone, own, w, from, 0, l, high, skin, stone, c.sky); wall(w, from, -0.3f, l);
				fill(b.stone, own, w, l, Lintel, r, high, skin, stone, c.sky); wall(w, l, Lintel, r);
				// A frame of larger stones, which also hides where the two walls meet.
				if (skin == Skin::Cave)
				{
					for (float e : {l, r}) { for (float z = 0; z < Lintel; z += 0.5f) { blob(b.stone, own, w.at(e + (e == l ? -0.14f : 0.14f) + own(-0.04f, 0.04f), z + 0.2f, 0.02f), {own(0.2f, 0.28f), own(0.2f, 0.28f), 0.42f}, 5, 8, stone * 1.35f, 0.22f); } }
					for (float e = -1; e <= 1.01f; e += 0.5f) { blob(b.stone, own, w.at(q.mid + e * Lane, Lintel + 0.16f + 0.12f * (1 - e * e), 0.02f), {0.3f, 0.3f, 0.24f}, 5, 8, stone * 1.35f, 0.22f); }
				}
				else for (float e : {l, r}) { for (float z = 0; z < Lintel - 0.1f; z += 0.47f) { block(b.stone, own, w.at(e + (e == l ? -0.1f : 0.1f), z + 0.235f, 0.02f), s % 2 ? V3{0.14f, own(0.16f, 0.24f), 0.225f} : V3{own(0.16f, 0.24f), 0.14f, 0.225f}, 0, stone * 1.2f, 0.05f); } }
				if (skin != Skin::Cave) { block(b.stone, own, w.at(q.mid, Lintel + 0.17f, 0.03f), s % 2 ? V3{0.17f, Lane + 0.3f, 0.18f} : V3{Lane + 0.3f, 0.17f, 0.18f}, 0, stone * 1.25f, 0.06f); }
				if (q.gap < 0)
				{
					// Daylight, and the way home.
					quad(b.glow, w.at(l, 0, -0.5f), w.at(r, 0, -0.5f), w.at(r, Lintel, -0.5f), w.at(l, Lintel, -0.5f), w.out, {0.75f, 0.85f, 1.0f}); hull(b, w.at(l, 0, -0.3f), w.at(r, Lintel, -0.5f));
					for (float e : {l, r}) { quad(b.stone, w.at(e, 0), w.at(e, 0, -0.5f), w.at(e, Lintel, -0.5f), w.at(e, Lintel), w.across * (e == l ? 1.0f : -1.0f), stone * 1.3f); }
					quad(b.stone, w.at(l, 0.01f), w.at(r, 0.01f), w.at(r, 0.01f, -0.5f), w.at(l, 0.01f, -0.5f), {0, 0, 1}, stone);
				}
				from = r;
			}
			fill(b.stone, own, w, from, 0, w.wide, high, skin, stone, c.sky); wall(w, from, -0.3f, w.wide);
		}
		sheet(b.stone, own, c, c.floor, true, skin, stone * 0.85f, pit, c.sky); 
		if (pit)
		{
			const float l = pit->x - 0.62f, r = pit->x + 0.62f, t = pit->y - 0.85f, e = pit->y + 0.85f, low = c.floor - 0.4f;
			hull(b, {c.x, c.y, low}, {c.x + c.w, t, c.floor}, true); hull(b, {c.x, e, low}, {c.x + c.w, c.y + c.h, c.floor}, true); hull(b, {c.x, t, low}, {l, e, c.floor}, true); hull(b, {r, t, low}, {c.x + c.w, e, c.floor}, true); hull(b, {l, t, low}, {r, e, c.floor});
		}
		else { hull(b, {c.x, c.y, c.floor - 0.4f}, {c.x + c.w, c.y + c.h, c.floor}, true); }
		if (!c.sky)
		{
			sheet(b.stone, own, c, c.floor + c.tall, false, skin, stone * 0.55f, nullptr, false); hull(b, {c.x - 0.3f, c.y - 0.3f, c.floor + c.tall + 0.02f}, {c.x + c.w + 0.3f, c.y + c.h + 0.3f, c.floor + c.tall + 0.3f}, true);
			if (skin != Skin::Cave)
			{
				// Ribs of stone, or beams, hold the roof up.
				const bool along = c.w > c.h; const int ribs = std::max(2, static_cast<int>((along ? c.w : c.h) / 2.1f)); const bool wood = h.kind == K::Cellar || h.kind == K::Barracks || h.kind == K::Store || h.kind == K::GreatHall || h.kind == K::Armoury;
				for (int k = 0; k < ribs; ++k) { const float t = (f(k) + 0.5f) / f(ribs); block(b.stone, own, along ? V3{c.x + c.w * t, c.y + c.h / 2, c.floor + c.tall - 0.13f} : V3{c.x + c.w / 2, c.y + c.h * t, c.floor + c.tall - 0.13f}, along ? V3{0.13f, c.h / 2, 0.14f} : V3{c.w / 2, 0.13f, 0.14f}, 0, wood ? oak * 1.3f : stone * 0.95f, 0.01f); }
			}
		}
		if (pit)
		{
			const V3 q = *pit; const float l = q.x - 0.62f, r = q.x + 0.62f, t = q.y - 0.85f, e = q.y + 0.85f, low = q.z - 2.2f;
			quad(b.stone, {l, t, q.z}, {l, e, q.z}, {l, e, low}, {l, t, low}, {1, 0, 0}, stone * 0.5f); quad(b.stone, {r, t, q.z}, {r, e, q.z}, {r, e, low}, {r, t, low}, {-1, 0, 0}, stone * 0.5f);
			quad(b.stone, {l, t, q.z}, {r, t, q.z}, {r, t, low}, {l, t, low}, {0, 1, 0}, stone * 0.4f); quad(b.stone, {l, e, q.z}, {r, e, q.z}, {r, e, low}, {l, e, low}, {0, -1, 0}, stone * 0.4f); quad(b.stone, {l, t, low}, {r, t, low}, {r, e, low}, {l, e, low}, {0, 0, 1}, {0.003f, 0.003f, 0.004f});
			const bool south = q.y > c.middle().y;  // they lead down away from the middle of the room
			for (int k = 0; k < 6; ++k) { const float y = (south ? t : e) + (south ? 1.0f : -1.0f) * (0.14f + 0.28f * f(k)); block(b.stone, own, {q.x, y, q.z - 0.1f - 0.3f * f(k) - 0.15f}, {0.6f, 0.14f, 0.15f}, 0, stone * (1.0f - 0.14f * f(k)), 0.03f); }
			for (float s : {l - 0.1f, r + 0.1f}) { if (s > c.x + 0.05f && s < c.x + c.w - 0.05f) { block(b.stone, own, {s, q.y, q.z + 0.11f}, {0.09f, 0.95f, 0.12f}, 0, stone * 1.2f, 0.05f); } }
		}
		if (up)
		{
			const V3 q = *up; const bool south = q.y > c.middle().y; const int steps = static_cast<int>(c.tall / 0.3f);
			for (int k = 0; k < steps; ++k) { const float run = std::min(0.28f, 1.7f / f(steps)), y = q.y + (south ? -0.85f : 0.85f) + (south ? 1.0f : -1.0f) * run * (f(k) + 0.5f); block(b.stone, own, {q.x, y, q.z + 0.15f * f(k + 1)}, {0.6f, run / 2, 0.15f * f(k + 1)}, 0, stone * 1.1f, 0.01f); }
			quad(b.stone, {q.x - 0.62f, q.y - 0.85f, q.z + c.tall - 0.3f}, {q.x + 0.62f, q.y - 0.85f, q.z + c.tall - 0.3f}, {q.x + 0.62f, q.y + 0.85f, q.z + c.tall - 0.3f}, {q.x - 0.62f, q.y + 0.85f, q.z + c.tall - 0.3f}, {0, 0, -1}, {0.004f, 0.004f, 0.005f});
			hull(b, {q.x - 0.6f, q.y + (south ? -0.4f : 0.4f), q.z}, {q.x + 0.6f, q.y + (south ? 0.85f : -0.85f), q.z + 2.4f});
			if (delve.halls[ix(i)].level == -1) { b.lamps.push_back({q + V3{0, south ? -0.5f : 0.5f, c.tall - 0.6f}, {0.6f, 0.75f, 1.0f}, 0.5f, i}); }  // a little of the day falls down the stair
		}
		furnish(b, own, h, c, i, kind, stone, taken);
	}
	return b;
}

// ---------------------------------------------------------------- what is in them

namespace
{
/** A figure that stands there and does not move, made of the same parts as the townspeople. */
void standing(Mesh& to, V3 at, float turn, figure::Doing doing, float seed, const std::vector<std::pair<figure::Bit, V3>>& parts, float size = 1)
{
	using B = figure::Bit;
	const figure::Body body = figure::assemble(figure::pose(doing, 0.1f, seed * 3, seed), 0); figure::Joint whole = figure::Joint::make({}, 0, 0, turn * 360 / Tau);
	for (const auto& [bit, colour] : parts)
	{
		const Mesh m = figure::shape(bit); std::vector<figure::Joint> where;
		switch (bit)
		{
		case B::Torso: where = {body.torso}; break; case B::Hem: case B::Skirt: case B::Lap: where = {body.hips}; break;
		case B::UpperArm: where = {body.upperArm[0], body.upperArm[1]}; break; case B::Forearm: where = {body.forearm[0], body.forearm[1]}; break; case B::Hand: where = {body.hand[0], body.hand[1]}; break;
		case B::Thigh: where = {body.thigh[0], body.thigh[1]}; break; case B::Shin: where = {body.shin[0], body.shin[1]}; break; case B::Shoe: where = {body.shoe[0], body.shoe[1]}; break;
		default: where = {body.head}; break;
		}
		for (const figure::Joint& own : where)
		{
			const figure::Joint j = whole * own; const int32_t first = static_cast<int32_t>(to.at.size());
			for (size_t i = 0; i < m.at.size(); ++i) { put(to, at + j.point(m.at[i]) * (0.01f * size), j.turn(m.out[i]), {m.colour[i].x * colour.x, m.colour[i].y * colour.y, m.colour[i].z * colour.z}); }
			for (const int32_t i : m.faces) { to.faces.push_back(first + i); }
		}
	}
}
}  // namespace

std::vector<V3> hauntSpots(const Plan& p, const Haunt& q)
{
	std::vector<V3> out; const Chamber& c = p.halls[ix(q.hall)]; const V3 mid = c.middle(); Dice own(static_cast<uint32_t>(q.hall) * 23 + 9);
	if (q.kind == HauntKind::Keeper) { return {mid + V3{0, c.h * 0.18f, 0}}; }
	const float in = q.kind == HauntKind::Rats ? 0.5f : q.kind == HauntKind::Bats ? 0.4f : q.kind == HauntKind::Spiders ? 1.3f : 1.0f, wide = q.kind == HauntKind::Dead ? 0.6f : 1.0f;
	for (int i = 0; i < std::min<int>(q.count, 26); ++i) { const float x = own(-1, 1) * (c.w / 2 - in) * wide, y = own(-1, 1) * (c.h / 2 - in) * wide; out.push_back(mid + V3{x, y, 0}); }
	return out;
}

Litter litter(const Delve& delve, uint32_t seed, int at, const Band* band, const std::vector<int>& trapped, int roused)
{
	Litter out; Mesh& m = out.things; const Plan p = plan(delve); Dice d(seed + 977);
	using B = figure::Bit;
	for (int i = 0; i < static_cast<int>(delve.relics.size()); ++i)
	{
		const Relic& q = delve.relics[ix(i)]; if (q.hidden || q.held != Held::There) { continue; }
		const V3 s = relicSpot(p, delve, i); Dice own(static_cast<uint32_t>(i) * 31 + q.look); const int k = q.look % 4;
		if (q.kind != RelicKind::Stone) { block(m, own, s + V3{0, 0, 0.07f}, {0.24f, 0.2f, 0.07f}, own(0, 1), {0.16f, 0.14f, 0.12f}, 0.1f); }
		const V3 on = s + V3{0, 0, 0.14f};
		switch (q.kind)
		{
		case RelicKind::Coins: for (int c = 0; c < 26; ++c) { blob(m, own, on + round(own(0, Tau), 0.16f * std::sqrt(own()), own(0.01f, 0.05f)), {0.022f, 0.022f, 0.006f}, 2, 6, gilt * own(0.8f, 1.5f), 0.02f); } if (k < 2) { blob(m, own, on + V3{0.05f, 0.08f, 0.08f}, {0.09f, 0.09f, 0.09f}, 5, 8, k ? V3{0.2f, 0.12f, 0.07f} : V3{0.3f, 0.15f, 0.08f}, 0.05f); } break;
		case RelicKind::Ring: for (int c = 0; c < 12; ++c) { const float a = Tau * f(c) / 12; limb(m, on + V3{std::cos(a) * 0.05f, 0, 0.06f + std::sin(a) * 0.05f}, on + V3{std::cos(a + Tau / 12) * 0.05f, 0, 0.06f + std::sin(a + Tau / 12) * 0.05f}, 0.009f, 0.009f, 5, k == 2 ? gilt * 1.4f : silver * 1.3f); } blob(m, own, on + V3{0, 0, 0.12f}, {0.018f, 0.018f, 0.015f}, 3, 5, k == 1 ? V3{0.5f, 0.02f, 0.03f} : silver, 0.02f); break;
		case RelicKind::Cup: { const V3 c = k == 1 ? V3{0.08f, 0.2f, 0.45f} : k == 2 ? gilt : k == 3 ? bone * 1.3f : silver * 1.2f; limb(m, on, on + V3{0, 0, 0.02f}, 0.06f, 0.05f, 8, c); limb(m, on, on + V3{0, 0, 0.1f}, 0.014f, 0.014f, 6, c); limb(m, on + V3{0, 0, 0.09f}, on + V3{0, 0, 0.2f}, 0.03f, 0.07f, 9, c); break; }
		case RelicKind::Chain: for (int c = 0; c < 16; ++c) { const float a = Tau * f(c) / 16; blob(m, own, on + V3{std::cos(a) * 0.15f, std::sin(a) * 0.11f, 0.012f}, {0.03f, 0.02f, 0.01f}, 3, 6, gilt * 1.3f, 0.02f); } blob(m, own, on + V3{0, 0.14f, 0.015f}, {0.05f, 0.05f, 0.012f}, 3, 8, gilt * 1.6f, 0.02f); break;
		case RelicKind::Sword: { const float l = k % 2 ? 0.85f : 0.42f; const V3 a = on + V3{-l / 2, 0, 0.03f}, b = on + V3{l / 2, 0.1f, 0.03f}, w = unit(b - a); block(m, own, mix(a, b, 0.58f), {l * 0.42f, 0.024f, 0.006f}, std::atan2(w.y, w.x), silver * 1.1f, 0.02f); block(m, own, a + w * (l * 0.16f), {0.015f, 0.09f, 0.015f}, std::atan2(w.y, w.x), gilt, 0.02f); limb(m, a, a + w * (l * 0.15f), 0.017f, 0.017f, 5, oak * 2); break; }
		case RelicKind::Book: block(m, own, on + V3{0, 0, 0.03f}, {0.12f, 0.09f, 0.03f}, 0.3f, {0.24f, 0.07f, 0.05f}, 0.02f); block(m, own, on + V3{0.005f, 0.005f, 0.03f}, {0.118f, 0.088f, 0.022f}, 0.3f, {0.6f, 0.55f, 0.42f}, 0.01f); break;
		case RelicKind::Letter: block(m, own, on + V3{0, 0, 0.008f}, {0.1f, 0.07f, 0.006f}, 0.5f, {0.62f, 0.56f, 0.42f}, 0.05f); blob(m, own, on + V3{0.02f, 0, 0.018f}, {0.016f, 0.016f, 0.006f}, 3, 6, {0.4f, 0.03f, 0.02f}, 0.05f); break;
		case RelicKind::Toy: blob(m, own, on + V3{0, 0, 0.1f}, {0.08f, 0.035f, 0.04f}, 4, 7, oak * 3, 0.04f); for (int c = 0; c < 4; ++c) { const V3 q2 = on + V3{c & 1 ? 0.05f : -0.05f, c & 2 ? 0.02f : -0.02f, 0}; limb(m, q2, q2 + V3{0, 0, 0.09f}, 0.01f, 0.012f, 4, oak * 3); } limb(m, on + V3{0.06f, 0, 0.11f}, on + V3{0.11f, 0, 0.19f}, 0.02f, 0.018f, 5, oak * 3); break;
		case RelicKind::Tools: for (int c = 0; c < 3; ++c) { const V3 q2 = on + V3{-0.16f, f(c) * 0.06f - 0.06f, 0.03f}; limb(m, q2, q2 + V3{0.3f, 0.02f, 0}, 0.014f, 0.014f, 5, oak * 2); block(m, own, q2 + V3{0.3f, 0.02f, 0}, {0.03f, 0.05f, 0.02f}, 0, iron * 3, 0.03f); } break;
		case RelicKind::Bone: blob(m, own, on + V3{0, 0, 0.06f}, {0.2f, 0.09f, 0.07f}, 5, 9, {0.5f, 0.42f, 0.5f}, 0.1f); for (int c = 0; c < 3; ++c) { limb(m, on + V3{f(c) * 0.11f - 0.11f, -0.09f, 0.03f}, on + V3{f(c) * 0.11f - 0.11f, 0.09f, 0.1f}, 0.012f, 0.012f, 4, gilt); } break;
		case RelicKind::Key: for (int c = 0; c < 8; ++c) { const float a = Tau * f(c) / 8; limb(m, on + round(a, 0.035f, 0.01f), on + round(a + Tau / 8, 0.035f, 0.01f), 0.009f, 0.009f, 4, iron * 4); } limb(m, on + V3{0.035f, 0, 0.01f}, on + V3{0.17f, 0, 0.01f}, 0.009f, 0.009f, 4, iron * 4); block(m, own, on + V3{0.15f, 0.025f, 0.01f}, {0.018f, 0.02f, 0.006f}, 0, iron * 4, 0.02f); break;
		default: block(m, own, s + V3{0, 0, 0.75f}, {0.42f, 0.11f, 0.75f}, 0, {0.3f, 0.28f, 0.25f}, 0.03f, {0, -0.06f, 1}); for (int r = 0; r < 6; ++r) { const float w = own(0.16f, 0.3f); block(m, own, s + V3{w - 0.31f, 0.125f - 0.014f * f(r), 1.25f - 0.12f * f(r)}, {w, 0.01f, 0.018f}, 0, {0.06f, 0.055f, 0.05f}, 0.1f); } break;
		}
		if (q.kind != RelicKind::Stone) { blob(out.glow, own, on + V3{0.02f, 0.03f, 0.34f}, {0.011f, 0.011f, 0.011f}, 3, 5, {1, 0.85f, 0.5f}, 0.01f); }  // a mote of light over whatever can be picked up
	}
	for (int h = 0; h < static_cast<int>(delve.haunts.size()); ++h)
	{
		const Haunt& q = delve.haunts[ix(h)];
		if (q.gone || h == roused) { continue; }
		const std::vector<V3> spots = hauntSpots(p, q);
		const Chamber& c = p.halls[ix(q.hall)]; const V3 mid = c.middle(); Dice own(static_cast<uint32_t>(q.hall) * 17 + 5);
		switch (q.kind)
		{
		case HauntKind::Rats:
			for (int i = 0; i < static_cast<int>(spots.size()); ++i) { const V3 s = spots[ix(i)]; const float a = own(0, Tau); blob(m, own, s + V3{0, 0, 0.07f}, {0.12f, 0.12f, 0.065f}, 4, 7, {0.07f, 0.055f, 0.045f}, 0.06f); blob(m, own, s + round(a, 0.13f, 0.07f), {0.055f, 0.055f, 0.045f}, 3, 6, {0.08f, 0.06f, 0.05f}, 0.05f); limb(m, s - round(a, 0.1f, -0.04f), s - round(a + 0.4f, 0.34f, -0.02f), 0.012f, 0.004f, 4, {0.2f, 0.12f, 0.1f}); for (float e : {-0.4f, 0.4f}) { blob(out.glow, own, s + round(a + e * 0.5f, 0.175f, 0.09f), {0.007f, 0.007f, 0.007f}, 2, 4, {0.9f, 0.3f, 0.1f}, 0); } }
			break;
		case HauntKind::Bats:
			for (int i = 0; i < static_cast<int>(spots.size()); ++i) { const V3 s = spots[ix(i)] + V3{0, 0, c.tall - 0.12f}; blob(m, own, s - V3{0, 0, 0.14f}, {0.05f, 0.05f, 0.12f}, 4, 6, {0.045f, 0.035f, 0.035f}, 0.08f); for (float e : {-1.0f, 1.0f}) { leaf(m, s + V3{e * 0.02f, 0, -0.02f}, {e * 0.25f, 0, -1}, {0, 1, 0}, 0.28f, 0.1f, {0.05f, 0.035f, 0.035f}); leaf(m, s + V3{e * 0.02f, 0, -0.02f}, {e * 0.25f, 0, -1}, {0, -1, 0}, 0.28f, 0.1f, {0.05f, 0.035f, 0.035f}); } }
			break;
		case HauntKind::Spiders:
			for (int i = 0; i < q.count; ++i)
			{
				const V3 s = spots[ix(std::min<int>(i, static_cast<int>(spots.size()) - 1))]; const float a = own(0, Tau); const V3 hide{0.05f, 0.04f, 0.045f}; blob(m, own, s + V3{0, 0, 0.5f} - round(a, 0.28f), {0.32f, 0.32f, 0.27f}, 6, 10, hide, 0.08f); blob(m, own, s + V3{0, 0, 0.42f} + round(a, 0.12f), {0.17f, 0.17f, 0.13f}, 5, 8, hide * 1.3f, 0.06f);
				for (int l = 0; l < 8; ++l) { const float t = a + (l < 4 ? 1.0f : -1.0f) * (0.55f + 0.6f * f(l % 4)); const V3 hip = s + round(t, 0.15f, 0.42f), knee = s + round(t, 0.58f, 0.78f), foot = s + round(t + (l < 4 ? 0.08f : -0.08f), 1.0f); limb(m, hip, knee, 0.035f, 0.028f, 5, hide * 1.4f); limb(m, knee, foot, 0.028f, 0.01f, 5, hide); }
				for (int e = 0; e < 6; ++e) { blob(out.glow, own, s + round(a + (f(e % 3) - 1) * 0.35f, 0.285f, 0.44f + 0.05f * f(e / 3)), {0.014f, 0.014f, 0.014f}, 2, 4, {0.9f, 0.12f, 0.05f}, 0); }
			}
			break;
		default:
			for (int i = 0; i < q.count; ++i)
			{
				const bool keeper = q.kind == HauntKind::Keeper; const V3 s = spots[ix(std::min<int>(i, static_cast<int>(spots.size()) - 1))]; const float a = std::atan2(mid.y - s.y, mid.x - s.x) + own(-0.6f, 0.6f);
				const V3 flesh = keeper ? V3{0.3f, 0.34f, 0.36f} : V3{0.33f, 0.31f, 0.22f}, coat = keeper ? V3{0.07f, 0.085f, 0.12f} : V3{0.1f, 0.085f, 0.06f};
				standing(m, s, a, keeper ? figure::Doing::Mourn : figure::Doing::Stand, f(i) + 0.3f, {{B::Torso, coat}, {B::Skirt, coat * 0.8f}, {B::UpperArm, coat}, {B::Forearm, coat * 0.9f}, {B::Hand, flesh}, {B::Shoe, flesh * 0.5f}, {B::Head, flesh}, {B::LongHair, {0.2f, 0.2f, 0.18f}}}, keeper ? 1.06f : 1.0f);
				standing(out.glow, s, a, keeper ? figure::Doing::Mourn : figure::Doing::Stand, f(i) + 0.3f, {{B::Eyes, keeper ? V3{0.5f, 0.8f, 1.0f} : V3{0.35f, 0.9f, 0.4f}}}, keeper ? 1.06f : 1.0f);
			}
			break;
		}
	}
	for (const int hall : trapped)
	{
		const Chamber& c = p.halls[ix(hall)]; Dice own(static_cast<uint32_t>(hall) + 400); const V3 s = c.middle() + V3{-c.w * 0.2f, c.h * 0.22f, 0.18f};
		standing(m, s, 0.4f, figure::Doing::Lie, 0.6f, {{B::Torso, {0.24f, 0.11f, 0.07f}}, {B::Hem, {0.24f, 0.11f, 0.07f}}, {B::UpperArm, {0.24f, 0.11f, 0.07f}}, {B::Forearm, {0.24f, 0.11f, 0.07f}}, {B::Hand, {0.5f, 0.32f, 0.22f}}, {B::Thigh, {0.12f, 0.1f, 0.08f}}, {B::Shin, {0.12f, 0.1f, 0.08f}}, {B::Shoe, oak}, {B::Head, {0.5f, 0.32f, 0.22f}}, {B::Hair, {0.1f, 0.05f, 0.03f}}});
		heap(m, own, s + V3{0.1f, 0.35f, -0.15f}, 0.55f, 0.35f, 12, {0.18f, 0.16f, 0.14f});
	}
	if (band && at >= 0 && at < static_cast<int>(p.halls.size()))
	{
		const Chamber& c = p.halls[ix(at)]; const int kind = static_cast<int>(band->kind), many = std::min<int>(band->count, 4); const figure::Frame& fr = figure::frame(kind);
		for (int i = 0; i < many; ++i)
		{
			const V3 s = c.middle() + V3{(f(i) - f(many - 1) / 2) * 1.5f, c.h * 0.24f, 0}; const figure::BeastBody body = figure::assemble(kind, 0, 0, 0, 0, f(i), f(i) * 0.7f); const figure::Joint whole = figure::Joint::make({}, 0, 0, -90);
			auto part = [&](figure::Limb l, const figure::Joint& own)
			{
				const Mesh q = figure::shape(kind, l); const figure::Joint j = whole * own; const int32_t first = static_cast<int32_t>(m.at.size());
				for (size_t v = 0; v < q.at.size(); ++v) { put(m, s + j.point(q.at[v]) * 0.01f, j.turn(q.out[v]), {q.colour[v].x * fr.colour.x, q.colour[v].y * fr.colour.y, q.colour[v].z * fr.colour.z}); }
				for (const int32_t v : q.faces) { m.faces.push_back(first + v); }
			};
			using L = figure::Limb;
			part(L::Trunk, body.trunk); part(L::Head, body.head); part(L::Tail, body.tail);
			for (size_t l = 0; l < 4; ++l) { part(l < 2 ? L::Fore : L::Hind, body.leg[l]); part(l < 2 ? L::ForeShin : L::HindShin, body.shin[l]); }
			if (fr.wings) { part(L::Wing, body.wing[0]); part(L::Wing, body.wing[1]); }
		}
	}
	return out;
}
}  // namespace hz::depths
