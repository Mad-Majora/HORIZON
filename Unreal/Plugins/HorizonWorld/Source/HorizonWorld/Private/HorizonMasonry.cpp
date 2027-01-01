#include "HorizonMasonry.h"

#include "HorizonClay.h"

#include <optional>

namespace hz::masonry
{
namespace
{
using namespace clay;
const V3 oak{0.115f, 0.062f, 0.03f}, pale{0.5f, 0.46f, 0.38f}, rubble{0.27f, 0.24f, 0.2f}, slates{0.13f, 0.16f, 0.2f}, gilt{0.5f, 0.33f, 0.07f}, flame{1.0f, 0.6f, 0.22f}, night{0.025f, 0.025f, 0.03f};

float f(int v) { return static_cast<float>(v); }

/** One side of a building, seen from outside: across runs to the right along it, up from the ground floor, and out of it. */
struct Front
{
	V3 foot, across, out;
	float wide = 0;
	V3 at(float a, float up, float proud = 0) const { return foot + across * a + out * proud + V3{0, 0, up}; }
	float turn() const { return std::atan2(out.y, out.x); }
};

/** A beam or stone laid on a wall. */
void lay(Mesh& m, const Front& w, float a, float up, float b, float high, float proud, V3 colour)
{
	const V3 p = w.at(a, up), q = w.at(b, up), r = w.at(b, high), s = w.at(a, high), o = w.out * proud;
	quad(m, p + o, q + o, r + o, s + o, w.out, colour);
	quad(m, s, r, r + o, s + o, {0, 0, 1}, colour * 1.15f); quad(m, p, q, q + o, p + o, {0, 0, -1}, colour * 0.6f);
	quad(m, p, p + o, s + o, s, w.across * -1, colour * 0.85f); quad(m, q, q + o, r + o, r, w.across, colour * 0.85f);
}
/** The same, from one point of the wall to another. */
void brace(Mesh& m, const Front& w, float a, float up, float b, float high, float thick, float proud, V3 colour)
{
	const V3 way = unit(w.across * (b - a) + V3{0, 0, high - up}), side = cross(w.out, way) * (thick / 2), p = w.at(a, up), q = w.at(b, high), o = w.out * proud;
	quad(m, p - side + o, q - side + o, q + side + o, p + side + o, w.out, colour);
	quad(m, p + side, q + side, q + side + o, p + side + o, side, colour * 0.9f); quad(m, p - side, q - side, q - side + o, p - side + o, side * -1, colour * 0.75f);
}
/** Two curves that meet in a point, standing on the heads of the jambs, with stone between them. */
void arch(Mesh& m, const Front& w, float mid, float half, float spring, float tall, float thick, float proud, V3 colour, V3 within)
{
	constexpr int Steps = 3;
	const V3 heart = w.at(mid, spring + tall * 0.3f, proud * 0.35f);
	for (int s = -1; s <= 1; s += 2)
	{
		auto curve = [&](float t) { return V3{mid + f(s) * half * (2 * std::cos(Tau / 6 * t) - 1), spring + tall * std::sin(Tau / 6 * t) / 0.866f, 0}; };
		for (int k = 0; k < Steps; ++k)
		{
			const V3 a = curve(f(k) / Steps), b = curve(f(k + 1) / Steps);
			brace(m, w, a.x, a.y, b.x, b.y, thick, proud, colour);
			const V3 pa = w.at(a.x, a.y, proud * 0.35f), pb = w.at(b.x, b.y, proud * 0.35f), base = w.at(mid, spring, proud * 0.35f);
			for (const V3& c : {heart}) { const int32_t i = put(m, pa, w.out, within), j = put(m, pb, w.out, within), l = put(m, c, w.out, within * 1.1f); face(m, i, j, l); }
			if (k == 0) { const int32_t i = put(m, pa, w.out, within), j = put(m, base, w.out, within), l = put(m, heart, w.out, within); face(m, i, j, l); }
		}
	}
}
void lamp(Work& to, V3 at, float size)
{
	Dice d(static_cast<uint32_t>(at.x * 91 + at.y * 37));
	blob(to.glow, d, at, {size * 0.55f, size * 0.55f, size * 0.8f}, 3, 5, flame, 0.03f, 1.1f);
	const V3 iron{0.06f, 0.05f, 0.045f};
	for (int k = 0; k < 4; ++k)
	{
		const V3 a = round(Tau * (f(k) + 0.5f) / 4, size * 0.8f), b = round(Tau * (f(k) + 1.5f) / 4, size * 0.8f), out = round(Tau * (f(k) + 1) / 4, 1), up{0, 0, size};
		const int32_t i = put(to.walls, at + a + up * 0.7f, unit(out + up), iron), j = put(to.walls, at + b + up * 0.7f, unit(out + up), iron), l = put(to.walls, at + up * 1.35f, unit(out + up), iron); face(to.walls, i, j, l);
		quad(to.walls, at + a * 0.8f - up * 0.95f, at + b * 0.8f - up * 0.95f, at + b * 0.8f - up * 0.72f, at + a * 0.8f - up * 0.72f, out, iron);
		const V3 thin = unit(cross(a, {0, 0, 1})) * (size * 0.06f);
		quad(to.walls, at + a * 0.85f - thin - up * 0.8f, at + a * 0.85f + thin - up * 0.8f, at + a * 0.85f + thin + up * 0.72f, at + a * 0.85f - thin + up * 0.72f, unit(a), iron);
	}
}

/** A slender round tower with long pointed windows and a roof like a thorn. */
void turret(Work& to, Dice& d, V3 foot, float reach, float tall, V3 stone, V3 roof, int storeys)
{
	constexpr int Around = 12;
	const int rings = std::max(4, static_cast<int>(tall / 0.9f));
	auto wide = [&](float z) { return reach * (1.22f - 0.22f * std::min(1.0f, std::max(0.0f, z) / 2.2f)) * (1 - 0.1f * std::max(0.0f, z) / tall); };
	for (int r = -1; r < rings; ++r)
	{
		const float low = tall * f(r) / f(rings), high = tall * f(r + 1) / f(rings), off = r % 2 ? 0.5f : 0.0f;
		for (int k = 0; k < Around; ++k)
		{
			const float a = Tau * (f(k) + off) / Around, b = Tau * (f(k + 1) + off) / Around;
			quad(to.walls, foot + round(a, wide(low), low), foot + round(b, wide(low), low), foot + round(b, wide(high), high), foot + round(a, wide(high), high), round((a + b) / 2, 1), stone * d(0.86f, 1.12f));
		}
	}
	auto band = [&](float z, float proud, float high) { for (int k = 0; k < Around; ++k) { const float a = Tau * f(k) / Around, b = Tau * f(k + 1) / Around, r = wide(z) + proud; quad(to.walls, foot + round(a, r, z), foot + round(b, r, z), foot + round(b, r, z + high), foot + round(a, r, z + high), round((a + b) / 2, 1), stone * 1.12f); quad(to.walls, foot + round(a, r, z + high), foot + round(b, r, z + high), foot + round(b, r - proud * 2, z + high + proud * 0.6f), foot + round(a, r - proud * 2, z + high + proud * 0.6f), {0, 0, 1}, stone * 1.2f); quad(to.walls, foot + round(a, r, z), foot + round(b, r, z), foot + round(b, r - proud * 2, z - proud), foot + round(a, r - proud * 2, z - proud), {0, 0, -1}, stone * 0.7f); } };
	band(tall - 0.25f, reach * 0.16f, 0.25f); band(tall * 0.62f, reach * 0.07f, 0.16f);
	const float start = d(0, Tau);
	for (int s = 0; s < storeys; ++s)
	{
		const bool top = s == storeys - 1;
		const float z = top ? tall - std::min(3.1f, reach * 1.9f) : tall * (0.28f + 0.3f * f(s)), high = std::min(2.3f, reach * 1.35f), half = reach * 0.26f;
		for (int k = 0; k < (top ? 4 : 1); ++k)
		{
			const float a = start + f(s) * 1.9f + Tau / 4 * f(k);
			const Front w{foot + round(a, wide(z) * 0.985f), {-std::sin(a), std::cos(a), 0}, {std::cos(a), std::sin(a), 0}, 0};
			// The uppermost room is lit. The stair below it is not.
			quad(top ? to.glow : to.walls, w.at(-half, z, 0.03f), w.at(half, z, 0.03f), w.at(half, z + high * 0.6f, 0.03f), w.at(-half, z + high * 0.6f, 0.03f), w.out, top ? flame * 0.5f : night);
			arch(to.walls, w, 0, half * 1.15f, z + high * 0.6f, high * 0.5f, reach * 0.1f, reach * 0.09f, stone * 1.15f, top ? stone * 0.9f : night);
			for (int e = -1; e <= 1; e += 2) { lay(to.walls, w, f(e) * half * 1.15f - reach * 0.05f, z - 0.05f, f(e) * half * 1.15f + reach * 0.05f, z + high * 0.6f, reach * 0.09f, stone * 1.15f); }
			lay(to.walls, w, -half * 1.4f, z - 0.15f, half * 1.4f, z, reach * 0.13f, stone * 1.15f);
		}
	}
	// The roof, a little hollow in its sides.
	const float peak = reach * 4.6f;
	constexpr int Rows = 7;
	auto slope = [&](int r) { const float t = f(r) / Rows; return V3{reach * 1.28f * std::pow(1 - t, 1.25f) + 0.02f, 0, tall + peak * t}; };
	for (int r = 0; r < Rows; ++r)
	{
		const V3 low = slope(r), high = slope(r + 1);
		for (int k = 0; k < Around; ++k)
		{
			const float a = Tau * (f(k) + (r % 2 ? 0.5f : 0.0f)) / Around, b = a + Tau / Around;
			quad(to.crown, foot + round(a, low.x * 1.05f, low.z - 0.06f), foot + round(b, low.x * 1.05f, low.z - 0.06f), foot + round(b, high.x, high.z), foot + round(a, high.x, high.z), unit(round((a + b) / 2, 1, 0.35f)), roof * d(0.8f, 1.2f));
		}
	}
	limb(to.crown, foot + V3{0, 0, tall + peak * 0.96f}, foot + V3{0, 0, tall + peak + reach * 0.9f}, reach * 0.05f, reach * 0.012f, 5, gilt);
	blob(to.crown, d, foot + V3{0, 0, tall + peak + reach * 0.12f}, {reach * 0.13f, reach * 0.13f, reach * 0.13f}, 4, 6, gilt, 0.02f, 1.3f);
}

/** Something green that somebody let climb, or planted to. */
void climber(Mesh& m, Dice& d, const Front& w, float from, float top)
{
	const V3 tint = d() < 0.35f ? V3{0.24f, 0.06f, 0.03f} : V3{0.07f, 0.15f, 0.035f};
	float a = from, up = Street;
	for (int k = 0; k < 6 && up < top; ++k) { const float b = a + d(-0.35f, 0.35f), z = up + top / 5; brace(m, w, a, up, b, z, 0.07f, 0.06f, oak); a = b; up = z; }
	const int leaves = static_cast<int>(70 * top / 3);
	for (int i = 0; i < leaves; ++i)
	{
		const float z = top * std::pow(d(), 0.75f), spread = 0.35f + 0.95f * std::sin(Tau / 2 * std::min(1.0f, z / top * 0.8f + 0.15f));
		const float x = std::clamp(from + d(-1, 1) * spread, 0.1f, std::max(0.1f, w.wide - 0.1f));
		leaf(m, w.at(x, z, d(0.05f, 0.24f)), w.across * d(-1, 1) + V3{0, 0, -1}, unit(w.out + any(d) * 0.35f + V3{0, 0, 0.4f}), d(0.22f, 0.42f), d(0.18f, 0.3f), tint * d(0.7f, 1.5f));
	}
}

struct Opening { float a; int floor; bool door; };

/** Doors, and a window wherever the builder of the walls leaves one: in the middle of a stretch longer than 2.2 m. */
std::vector<Opening> openings(const Place& p, const Front& w)
{
	std::vector<Opening> all;
	for (const Room& r : p.rooms)
	{
		if (r.floor < 0) { continue; }
		// Is one side of this room part of this front?
		const V3 c[4] = {{r.x, r.y, 0}, {r.x + r.w, r.y, 0}, {r.x + r.w, r.y + r.h, 0}, {r.x, r.y + r.h, 0}};
		for (int s = 0; s < 4; ++s)
		{
			const V3 a = c[s] - w.foot, b = c[(s + 1) % 4] - w.foot;
			if (std::fabs(dot(a, w.out)) > 0.25f || std::fabs(dot(b, w.out)) > 0.25f) { continue; }
			const float from = std::min(dot(a, w.across), dot(b, w.across)), to = std::max(dot(a, w.across), dot(b, w.across));
			if (to - from < 0.5f) { continue; }
			std::vector<float> gaps;
			for (const Door& o : p.doors) { const V3 at = V3{o.x, o.y, 0} - w.foot; const float along = dot(at, w.across); if (o.floor == r.floor && std::fabs(dot(at, w.out)) < 0.25f && along > from && along < to) { gaps.push_back(along); } }
			std::sort(gaps.begin(), gaps.end());
			float cursor = from;
			for (size_t g = 0; g <= gaps.size(); ++g)
			{
				const float end = g < gaps.size() ? gaps[g] - 0.55f : to;
				if (end - cursor > 2.2f) { all.push_back({(cursor + end) / 2, r.floor, false}); }
				if (g < gaps.size()) { all.push_back({gaps[g], r.floor, true}); cursor = gaps[g] + 0.55f; }
			}
		}
	}
	return all;
}
}  // namespace

Work dress(const Place& p)
{
	Work to;
	float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
	for (const Room& r : p.rooms) { if (r.floor < 0) { continue; } x0 = std::min(x0, r.x); y0 = std::min(y0, r.y); x1 = std::max(x1, r.x + r.w); y1 = std::max(y1, r.y + r.h); }
	if (x1 <= x0 || p.outdoor) { return to; }
	Dice d(static_cast<uint32_t>(p.id) * 131u + static_cast<uint32_t>(p.tx) * 17u + static_cast<uint32_t>(p.ty));
	Mesh& m = to.walls;
	const bool grand = p.kind == PlaceKind::Temple || p.kind == PlaceKind::Hall, stone = grand || p.kind == PlaceKind::Watch || p.kind == PlaceKind::School || p.kind == PlaceKind::Smithy || p.kind == PlaceKind::Mill;
	const V3 paints[] = {{0.11f, 0.2f, 0.16f}, {0.25f, 0.07f, 0.05f}, {0.1f, 0.14f, 0.24f}, {0.28f, 0.19f, 0.06f}, {0.17f, 0.19f, 0.11f}}, paint = paints[d.next() % 5];
	const V3 tiles[] = {{0.2f, 0.065f, 0.035f}, {0.24f, 0.1f, 0.05f}, {0.15f, 0.07f, 0.05f}, {0.19f, 0.13f, 0.065f}}, roof = grand ? slates : tiles[d.next() % 4];
	const float top = f(p.floors) * Storey;
	const Front sides[4] = {{{x0, y1, 0}, {1, 0, 0}, {0, 1, 0}, x1 - x0}, {{x0, y0, 0}, {0, 1, 0}, {-1, 0, 0}, y1 - y0}, {{x1, y0, 0}, {-1, 0, 0}, {0, -1, 0}, x1 - x0}, {{x1, y1, 0}, {0, -1, 0}, {1, 0, 0}, y1 - y0}};
	constexpr float Skin = 0.075f;  // half the thickness of a wall
	for (int s = 0; s < 4; ++s)
	{
		Front w = sides[s];
		const std::vector<Opening> open = openings(p, w);
		w.foot = w.foot + w.out * Skin;
		auto clear = [&](float a, int floor, float room) { for (const Opening& o : open) { if (o.floor == floor && std::fabs(o.a - a) < room) { return false; } } return true; };
		// A foot of rough stones, and dressed ones up the corners.
		for (float a = 0; a < w.wide - 0.1f;)
		{
			const float b = std::min(w.wide, a + d(0.7f, 1.3f)), mid = (a + b) / 2;
			bool door = false;
			for (const Opening& o : open) { door |= o.door && o.floor == 0 && std::fabs(o.a - mid) < 0.55f + (b - a) / 2; }
			if (!door) { lay(m, w, a, Street - 0.4f, b - 0.03f, d(0.32f, 0.52f), d(0.07f, 0.13f), rubble * d(0.8f, 1.25f)); }
			a = b;
		}
		const float corners = stone ? top : Storey;
		for (float z = 0.45f, k = 0; z < corners - 0.2f; z += 0.45f, k += 1)
		{
			const float long_ = static_cast<int>(k) % 2 == s % 2 ? 0.62f : 0.36f;
			lay(m, w, -Skin - 0.07f, z, long_, z + 0.42f, 0.07f, pale * d(0.8f, 1.05f)); lay(m, w, w.wide - (long_ == 0.62f ? 0.36f : 0.62f), z, w.wide + Skin + 0.07f, z + 0.42f, 0.07f, pale * d(0.8f, 1.05f));
		}
		for (int floor = 0; floor < p.floors; ++floor)
		{
			const float z = f(floor) * Storey;
			const bool framed = !stone && (floor > 0 || p.floors == 1);
			if (floor > 0 && stone) { lay(m, w, -Skin, z - 0.16f, w.wide + Skin, z + 0.06f, 0.11f, pale * 0.95f); }
			if (framed)
			{
				if (floor > 0) { lay(m, w, -Skin - 0.1f, z - 0.2f, w.wide + Skin + 0.1f, z + 0.1f, 0.14f, oak); }
				lay(m, w, -Skin - 0.05f, z + Storey - 0.24f, w.wide + Skin + 0.05f, z + Storey - 0.02f, 0.1f, oak);
				const float from = z + (floor > 0 ? 0.1f : 0.5f), to_ = z + Storey - 0.24f;
				const int bays = std::max(2, static_cast<int>(w.wide / 1.35f));
				for (int b = 0; b <= bays; ++b)
				{
					const float a = std::clamp(w.wide * f(b) / f(bays), 0.08f, w.wide - 0.08f);
					if (clear(a, floor, 1.02f)) { lay(m, w, a - 0.085f, from, a + 0.085f, to_, d(0.07f, 0.1f), oak * d(0.85f, 1.2f)); }
					if (b == bays) { break; }
					const float n = w.wide * f(b + 1) / f(bays), mid = (a + n) / 2;
					if (!clear(mid, floor, 1.3f)) { continue; }
					const int look = (b * 7 + static_cast<int>(p.id)) % 4;
					if (look == 0) { brace(m, w, a, from, n, to_, 0.14f, 0.075f, oak); }
					else if (look == 1) { brace(m, w, n, from, a, to_, 0.14f, 0.075f, oak); }
					else { lay(m, w, a, z + 1.5f, n, z + 1.63f, 0.07f, oak); if (look == 2) { brace(m, w, a, from, mid, z + 1.5f, 0.11f, 0.07f, oak); brace(m, w, n, from, mid, z + 1.5f, 0.11f, 0.07f, oak); } }
				}
			}
		}
		for (const Opening& o : open)
		{
			const float z = f(o.floor) * Storey;
			if (o.door)
			{
				for (int e = -1; e <= 1; e += 2) { lay(m, w, o.a + f(e) * 0.68f - 0.13f, Street, o.a + f(e) * 0.68f + 0.13f, z + 2.2f, 0.16f, pale); }
				arch(m, w, o.a, 0.68f, z + 2.18f, 0.8f, 0.2f, 0.16f, pale, paint * 0.8f);
				for (int k = 0; k < 2; ++k) { lay(m, w, o.a - 0.85f - 0.12f * f(1 - k), Street - 0.3f, o.a + 0.85f + 0.12f * f(1 - k), Street + (k ? 0.13f : 0.02f), k ? 0.3f : 0.6f, pale * 0.8f); }
				continue;
			}
			for (int e = -1; e <= 1; e += 2)
			{
				lay(m, w, o.a + f(e) * 0.56f - 0.08f, z + 0.9f, o.a + f(e) * 0.56f + 0.08f, z + 2.0f, 0.1f, pale);
				if (stone) { continue; }
				// A painted shutter, folded back.
				const float a = o.a + f(e) * 0.88f;
				lay(m, w, a - 0.22f, z + 0.97f, a + 0.22f, z + 2.0f, 0.06f, paint * d(0.85f, 1.15f)); lay(m, w, a - 0.2f, z + 1.15f, a + 0.2f, z + 1.23f, 0.085f, paint * 0.7f); lay(m, w, a - 0.2f, z + 1.75f, a + 0.2f, z + 1.83f, 0.085f, paint * 0.7f);
			}
			lay(m, w, o.a - 0.72f, z + 0.8f, o.a + 0.72f, z + 0.94f, 0.2f, pale); lay(m, w, o.a - 0.04f, z + 0.94f, o.a + 0.04f, z + 2.0f, -0.02f, oak);
			arch(m, w, o.a, 0.57f, z + 1.98f, 0.82f, 0.15f, 0.11f, pale, stone ? pale * 0.6f : pale * 0.8f);
			lamp(to, w.at(o.a + 0.2f, z + 1.62f, -0.16f), 0.15f);
			if (!stone && d() < 0.45f)
			{
				lay(m, w, o.a - 0.5f, z + 0.66f, o.a + 0.5f, z + 0.86f, 0.3f, oak);
				const V3 petals[] = {{0.6f, 0.07f, 0.05f}, {0.7f, 0.55f, 0.4f}, {0.55f, 0.25f, 0.5f}, {0.7f, 0.42f, 0.05f}}, petal = petals[d.next() % 4];
				for (int k = 0; k < 16; ++k) { leaf(m, w.at(o.a + d(-0.48f, 0.48f), z + d(0.84f, 0.95f), d(0.1f, 0.3f)), any(d) + w.out * 0.6f, unit(w.out + V3{0, 0, 1}), 0.2f, 0.13f, k % 2 ? petal * d(0.8f, 1.2f) : V3{0.07f, 0.15f, 0.04f}); }
			}
		}
		if (!grand && d() < 0.3f) { const float a = d(0.15f, 0.85f) * w.wide; if (clear(a, 0, 1.5f)) { climber(m, d, w, a, d(0.7f, 1.0f) * top); } }
		if (grand)
		{
			const int count = std::max(2, static_cast<int>(w.wide / 4));
			for (int k = 1; k < count; ++k)
			{
				const float a = w.wide * f(k) / f(count);
				if (!clear(a, 0, 1.0f)) { continue; }
				lay(m, w, a - 0.35f, Street - 0.3f, a + 0.35f, top * 0.55f, 0.85f, pale * 0.85f); lay(m, w, a - 0.28f, top * 0.55f, a + 0.28f, top - 0.3f, 0.45f, pale * 0.9f);
				limb(m, w.at(a, top - 0.3f, 0.25f), w.at(a, top + 1.1f, 0.25f), 0.24f, 0.02f, 4, pale);
			}
		}
	}

	// The roof: courses of tiles, each lying over the one below.
	const bool along = x1 - x0 >= y1 - y0;  // the way the ridge runs
	const V3 mid{(x0 + x1) / 2, (y0 + y1) / 2, top}, ridge = along ? V3{1, 0, 0} : V3{0, 1, 0}, down = along ? V3{0, 1, 0} : V3{1, 0, 0};
	const float half = (along ? y1 - y0 : x1 - x0) / 2 + Eaves, length = (along ? x1 - x0 : y1 - y0) / 2 + Eaves, rise = half * Pitch;
	const float fall = std::sqrt(half * half + rise * rise);
	const int rows = std::max(6, static_cast<int>(fall / 0.8f)), cols = std::max(6, static_cast<int>(length * 2 / 1.15f));
	for (int s = -1; s <= 1; s += 2)
	{
		const V3 out = unit(down * (f(s) * rise) + V3{0, 0, half});
		auto at = [&](float u, float v, float proud) { return mid + ridge * (u * length) + down * (f(s) * half * v) + V3{0, 0, rise * (1 - v) + 0.06f} + out * proud; };
		for (int r = 0; r < rows; ++r)
		{
			const float v0 = f(r) / f(rows), v1 = (f(r) + 1.12f) / f(rows), slip = r % 2 ? 0.5f : 0.0f;
			for (int c = 0; c <= cols; ++c)
			{
				const float u0 = std::clamp((f(c) - slip) / f(cols) * 2 - 1, -1.0f, 1.0f), u1 = std::clamp((f(c) + 1 - slip) / f(cols) * 2 - 1, -1.0f, 1.0f);
				if (u1 - u0 < 0.01f) { continue; }
				const float lift = d(0.07f, 0.14f), sag = d(-0.02f, 0.03f);
				V3 colour = roof * d(0.72f, 1.3f);
				if (d() < 0.16f * v0) { colour = mix(colour, {0.09f, 0.12f, 0.04f}, 0.6f); }  // moss
				const V3 a = at(u0, v0, 0.02f), b = at(u1, v0, 0.02f), e = at(u1, v1 + sag, lift), g = at(u0, v1 + sag, lift);
				quad(to.crown, a, b, e, g, out, colour); quad(to.crown, g, e, at(u1, v1 + sag, 0), at(u0, v1 + sag, 0), down * f(s), colour * 0.5f);
			}
		}
		// Boards along the gables, that cross at the top.
		for (int e = -1; e <= 1; e += 2)
		{
			const V3 low = at(f(e), 1.06f, 0.1f), high = at(f(e), -0.1f, 0.1f), outward = ridge * (f(e) * 0.07f), under = out * -0.3f;
			quad(to.crown, low + outward, high + outward, high + outward + under, low + outward + under, ridge * f(e), grand ? pale : oak);
			quad(to.crown, low + outward, high + outward, high - outward, low - outward, out, grand ? pale : oak * 1.2f);
		}
	}
	for (int c = 0; c < cols; ++c) { const float u = (f(c) + 0.5f) / f(cols) * 2 - 1; block(to.crown, d, mid + ridge * (u * length) + V3{0, 0, rise + 0.12f}, {length / f(cols) * 1.02f, 0.17f, 0.11f}, along ? 0 : Tau / 4, roof * 0.8f, 0.05f); }
	for (const Furn& h : p.furniture)
	{
		if (h.kind != FurnKind::Hearth && h.kind != FurnKind::Oven) { continue; }
		if (p.rooms[static_cast<size_t>(h.room)].floor < 0) { continue; }
		const V3 foot{h.x + h.w / 2, h.y + h.h / 2, 0};
		const float off = std::fabs(dot(foot - mid, down)), peak = top + rise * (1 - std::min(1.0f, off / half)) + 1.5f;
		for (float z = top - 0.1f; z < std::max(peak, top + rise * 0.75f + 0.6f); z += 0.5f) { block(to.crown, d, {foot.x, foot.y, z + 0.25f}, {0.48f, 0.42f, 0.26f}, 0, rubble * 1.1f, 0.06f); }
		block(to.crown, d, {foot.x, foot.y, std::max(peak, top + rise * 0.75f + 0.6f) + 0.1f}, {0.58f, 0.52f, 0.1f}, 0, pale * 0.8f, 0.04f);
		for (int k = -1; k <= 1; k += 2) { limb(to.crown, {foot.x + 0.2f * f(k), foot.y, std::max(peak, top + rise * 0.75f + 0.6f) + 0.15f}, {foot.x + 0.2f * f(k), foot.y, std::max(peak, top + rise * 0.75f + 0.6f) + 0.75f}, 0.15f, 0.12f, 6, {0.33f, 0.14f, 0.08f}); }
		break;
	}
	// A window in the roof, with a small steep roof of its own.
	if (!grand && length > 4.5f && half > 3.5f && d() < 0.65f)
	{
		const float s = p.facing == 0 || p.facing == 3 ? 1.0f : -1.0f, u = d(-0.45f, 0.45f), deep = 1.5f, wide = 0.75f, sill = 0.55f;
		const V3 base = mid + ridge * (u * length) + V3{0, 0, sill};
		const float front = half * (1 - sill / rise) - 0.35f;
		const Front w{base + down * (s * front) - ridge * (wide * (along ? s : -s)), ridge * (along ? s : -s), down * s, wide * 2};
		quad(to.crown, w.at(0, -0.3f), w.at(wide * 2, -0.3f), w.at(wide * 2, 1.2f), w.at(0, 1.2f), w.out, {0.4f, 0.35f, 0.27f});
		const int32_t i = put(to.crown, w.at(0, 1.2f), w.out, {0.4f, 0.35f, 0.27f}), j = put(to.crown, w.at(wide * 2, 1.2f), w.out, {0.4f, 0.35f, 0.27f}), k = put(to.crown, w.at(wide, 2.4f), w.out, {0.4f, 0.35f, 0.27f}); face(to.crown, i, j, k);
		quad(to.glow, w.at(wide - 0.3f, 0.2f, 0.04f), w.at(wide + 0.3f, 0.2f, 0.04f), w.at(wide + 0.3f, 1.05f, 0.04f), w.at(wide - 0.3f, 1.05f, 0.04f), w.out, flame * 0.45f);
		arch(to.crown, w, wide, 0.36f, 1.03f, 0.55f, 0.11f, 0.1f, pale, pale * 0.7f);
		for (int e = -1; e <= 1; e += 2)
		{
			lay(to.crown, w, wide + f(e) * 0.36f - 0.06f, 0.15f, wide + f(e) * 0.36f + 0.06f, 1.05f, 0.1f, pale);
			const V3 side = w.across * f(e), eave = w.at(wide + f(e) * (wide + 0.22f), 1.0f, 0.3f), tip = w.at(wide, 2.62f, 0.3f), back = w.out * -(deep + 1.1f);
			quad(to.crown, eave, tip, tip + back, eave + back, unit(side * 1.5f + V3{0, 0, 1}), roof); quad(to.crown, eave, tip, tip - V3{0, 0, 0.2f}, eave - V3{0, 0, 0.2f}, w.out, oak);
			quad(to.crown, w.at(wide + f(e) * wide, -0.3f), w.at(wide + f(e) * wide, 1.2f), w.at(wide + f(e) * wide, 1.2f) - w.out * deep, w.at(wide + f(e) * wide, -0.3f) - w.out * deep, side, V3{0.36f, 0.31f, 0.24f});
		}
		lay(to.crown, w, wide - 0.5f, 0.08f, wide + 0.5f, 0.2f, 0.15f, pale);
	}
	// What the elves taught them: a slender tower at a corner.
	float reach = 0, tall = 0;
	switch (p.kind)
	{
	case PlaceKind::Temple: reach = 2.1f; tall = 23; break;
	case PlaceKind::Hall: reach = 1.6f; tall = 19; break;
	case PlaceKind::Watch: reach = 1.5f; tall = 15; break;
	case PlaceKind::School: reach = 1.05f; tall = 10; break;
	case PlaceKind::Tavern: reach = 1.0f; tall = top + 4; break;
	default: if (p.kind == PlaceKind::House && p.floors > 1 && p.tw * p.th >= 20 && d() < 0.16f) { reach = 0.85f; tall = top + 3; } break;
	}
	if (reach > 0)
	{
		const int back = (p.facing + (d() < 0.5f ? 1 : 3)) % 4;  // beside the front, where the street sees it
		const V3 front = sides[p.facing].out, side = sides[back].out;
		const V3 corner{(front.x + side.x) > 0 ? x1 : x0, (front.y + side.y) > 0 ? y1 : y0, Street};
		turret(to, d, corner + unit(front + side) * (reach * 0.98f + 0.05f), reach, tall, mix(pale, {0.58f, 0.56f, 0.52f}, 0.5f), slates, reach > 1.3f ? 3 : 2);
		if (p.kind == PlaceKind::Temple) { turret(to, d, V3{front.x + side.x > 0 ? (front.x != 0 ? x1 : x0) : (front.x != 0 ? x0 : x1), front.y + side.y > 0 ? (front.y != 0 ? y1 : y0) : (front.y != 0 ? y0 : y1), Street} + unit(front - side) * 1.25f, 1.2f, 14, mix(pale, {0.58f, 0.56f, 0.52f}, 0.5f), slates, 2); }
	}
	return to;
}

Mesh site(const Place& p, float far)
{
	Mesh m;
	float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
	for (const Room& r : p.rooms) { if (r.floor < 0) { continue; } x0 = std::min(x0, r.x); y0 = std::min(y0, r.y); x1 = std::max(x1, r.x + r.w); y1 = std::max(y1, r.y + r.h); }
	if (x1 <= x0) { x0 = f(p.tx) * kTile + 0.5f; y0 = f(p.ty) * kTile + 0.5f; x1 = f(p.tx + p.tw) * kTile - 0.5f; y1 = f(p.ty + p.th) * kTile - 0.5f; }
	Dice d(static_cast<uint32_t>(p.id) * 977u + 5u);
	const V3 raw{0.36f, 0.22f, 0.1f}, string{0.5f, 0.44f, 0.32f}, corner[4] = {{x0, y1, Street}, {x0, y0, Street}, {x1, y0, Street}, {x1, y1, Street}};
	for (int s = 0; s < 4; ++s)
	{
		const V3 a = corner[s], b = corner[(s + 1) % 4], out = unit(a - V3{(x0 + x1) / 2, (y0 + y1) / 2, Street});
		limb(m, a + out * 0.25f - V3{0, 0, 0.2f}, a + out * 0.25f + V3{0, 0, 0.75f}, 0.045f, 0.035f, 4, raw);
		const V3 from = corner[s] + out * 0.25f + V3{0, 0, 0.55f}, to = b + unit(b - V3{(x0 + x1) / 2, (y0 + y1) / 2, Street}) * 0.25f + V3{0, 0, 0.55f};
		limb(m, from, to, 0.012f, 0.012f, 3, string);
	}
	if (far <= 0) { return m; }
	// What it is being made of, stacked in the middle of the floor until it is used.
	const V3 mid{(x0 + x1) / 2, (y0 + y1) / 2, Street};
	const int beams = static_cast<int>(14 * (1 - far) + 2);
	for (int k = 0; k < beams; ++k) { const int row = k < 6 ? 0 : k < 11 ? 1 : 2, at = k < 6 ? k : k < 11 ? k - 6 : k - 11; block(m, d, mid + V3{d(-0.15f, 0.15f), (f(at) + f(row) * 0.5f) * 0.24f - 0.6f, 0.1f + f(row) * 0.2f}, {1.5f, 0.1f, 0.09f}, d(-0.03f, 0.03f), raw * d(0.8f, 1.2f), 0.02f); }
	for (int k = 0; k < 9; ++k) { block(m, d, mid + V3{d(-1.2f, 1.2f), d(1.1f, 1.9f), 0.12f}, {d(0.16f, 0.26f), d(0.14f, 0.2f), 0.14f}, d(0, Tau), rubble * d(0.8f, 1.2f), 0.06f); }

	const float top = f(p.floors) * Storey, up = std::min(1.0f, far / 0.7f) * top;
	const Front sides[4] = {{{x0, y1, 0}, {1, 0, 0}, {0, 1, 0}, x1 - x0}, {{x0, y0, 0}, {0, 1, 0}, {-1, 0, 0}, y1 - y0}, {{x1, y0, 0}, {-1, 0, 0}, {0, -1, 0}, x1 - x0}, {{x1, y1, 0}, {0, -1, 0}, {1, 0, 0}, y1 - y0}};
	for (const Front& w : sides)
	{
		std::vector<float> gaps;
		for (const Opening& o : openings(p, w)) { if (o.door && o.floor == 0) { gaps.push_back(o.a); } }
		auto clear = [&](float a) { for (const float g : gaps) { if (std::fabs(g - a) < 0.75f) { return false; } } return true; };
		for (float a = 0.25f; a < w.wide; a += 0.55f)  // the foot of the wall comes first
		{
			if (clear(a) && far > 0.05f) { block(m, d, w.at(a, Street + 0.22f), {0.27f, 0.17f, 0.24f}, std::atan2(w.across.y, w.across.x), rubble * d(0.8f, 1.25f), 0.04f); }
		}
		const int bays = std::max(2, static_cast<int>(w.wide / 1.35f));
		for (int b = 0; b <= bays; ++b)
		{
			const float a = std::clamp(w.wide * f(b) / f(bays), 0.08f, w.wide - 0.08f);
			if (up > 0.5f && clear(a)) { limb(m, w.at(a, Street), w.at(a, std::max(up, 0.9f)), 0.1f, 0.09f, 4, raw * d(0.8f, 1.1f)); }
			if (b < bays && (b * 5 + static_cast<int>(p.id)) % 3 == 0 && up >= Storey && clear(a + w.wide / f(bays) / 2)) { limb(m, w.at(a, 0.3f), w.at(w.wide * f(b + 1) / f(bays), Storey - 0.2f), 0.06f, 0.06f, 4, raw * 0.9f); }
		}
		for (int floor = 1; floor <= p.floors; ++floor) { if (up >= f(floor) * Storey - 0.01f) { limb(m, w.at(-0.1f, f(floor) * Storey - 0.1f), w.at(w.wide + 0.1f, f(floor) * Storey - 0.1f), 0.12f, 0.12f, 4, raw); } }
		// Poles and a plank to stand on.
		if (up > 1.5f && up < top && &w != &sides[p.facing])
		{
			for (int k = 0; k < 3; ++k) { limb(m, w.at(w.wide * (0.1f + 0.4f * f(k)), Street, 1.1f), w.at(w.wide * (0.1f + 0.4f * f(k)), up + 1, 1.1f), 0.05f, 0.04f, 5, oak * 2); }
			const V3 plank = w.at(w.wide / 2, up - 1.1f, 0.75f);
			block(m, d, plank, {w.wide * 0.46f, 0.3f, 0.03f}, std::atan2(w.across.y, w.across.x), raw * 1.1f, 0.01f);
		}
	}
	if (far <= 0.7f) { return m; }
	const bool along = x1 - x0 >= y1 - y0;
	const V3 ridge = along ? V3{1, 0, 0} : V3{0, 1, 0}, down = along ? V3{0, 1, 0} : V3{1, 0, 0}, high{mid.x, mid.y, top};
	const float half = (along ? y1 - y0 : x1 - x0) / 2 + Eaves, length = (along ? x1 - x0 : y1 - y0) / 2, rise = half * Pitch, share = (far - 0.7f) / 0.3f;
	const int pairs = std::max(3, static_cast<int>(length * 2 / 0.9f)), stand = std::max(1, static_cast<int>(share * f(pairs + 1)));
	for (int k = 0; k < stand && k <= pairs; ++k)
	{
		const V3 at = high + ridge * (length * (2 * f(k) / f(pairs) - 1)), peak = at + V3{0, 0, rise};
		for (int s = -1; s <= 1; s += 2) { limb(m, at + down * (f(s) * half), peak, 0.085f, 0.07f, 4, raw * d(0.85f, 1.15f)); }
		limb(m, at + down * (half * 0.45f) + V3{0, 0, rise * 0.55f}, at - down * (half * 0.45f) + V3{0, 0, rise * 0.55f}, 0.06f, 0.06f, 4, raw);
	}
	limb(m, high - ridge * length + V3{0, 0, rise}, high + ridge * (length * std::min(1.0f, 2 * share - 1 + 0.1f)) + V3{0, 0, rise}, 0.08f, 0.08f, 4, raw);
	return m;
}

Mesh tent(V3 at, float turn, uint32_t seed)
{
	Mesh m;
	Dice d(seed);
	const V3 canvases[] = {{0.5f, 0.44f, 0.33f}, {0.44f, 0.36f, 0.24f}, {0.4f, 0.4f, 0.35f}, {0.46f, 0.3f, 0.2f}}, canvas = canvases[d.next() % 4];
	const V3 long_{std::cos(turn), std::sin(turn), 0}, side{-long_.y, long_.x, 0};
	const float deep = d(1.5f, 1.8f), wide = d(1.15f, 1.4f), tall = d(1.75f, 2.0f);
	constexpr int Rows = 5, Cols = 5;
	// The ridge sags between its poles, and each side is a little hollow.
	auto sheet = [&](int s, int r, int c)
	{
		const float u = 2 * f(c) / Cols - 1, v = f(r) / Rows, sag = 0.14f * (1 - u * u) * (1 - v), hollow = 0.16f * std::sin(v * Tau / 2);
		return at + long_ * (u * deep * (1 + 0.06f * v)) + side * (f(s) * (wide * v - hollow)) + V3{0, 0, tall * (1 - v) - sag - hollow * 0.3f + 0.02f};
	};
	for (int s = -1; s <= 1; s += 2)
	{
		const V3 out = unit(side * (f(s) * tall) + V3{0, 0, wide});
		for (int r = 0; r < Rows; ++r)
		{
			for (int c = 0; c < Cols; ++c)
			{
				const V3 tint = (r * 7 + c * 3 + static_cast<int>(seed)) % 17 == 0 ? V3{0.3f, 0.16f, 0.1f} : canvas * d(0.9f, 1.1f);  // patched
				quad(m, sheet(s, r, c), sheet(s, r, c + 1), sheet(s, r + 1, c + 1), sheet(s, r + 1, c), out, tint);
				const V3 in = out * -0.02f;
				quad(m, sheet(s, r, c) + in, sheet(s, r, c + 1) + in, sheet(s, r + 1, c + 1) + in, sheet(s, r + 1, c) + in, out * -1, tint * 0.45f);
			}
		}
		// The back is closed, and the front hangs half open.
		const V3 top = at - long_ * deep + V3{0, 0, tall}, foot = at - long_ * (deep * 1.06f);
		const int32_t i = put(m, top, long_ * -1, canvas * 0.9f), j = put(m, foot, long_ * -1, canvas * 0.8f), k = put(m, foot + side * (f(s) * wide), long_ * -1, canvas * 0.85f);
		face(m, i, j, k);
		const V3 head = at + long_ * deep + V3{0, 0, tall}, end = at + long_ * (deep * 1.06f) + side * (f(s) * wide), flap = at + long_ * (deep + 0.45f) + side * (f(s) * wide * 0.72f) + V3{0, 0, 0.05f};
		for (const float way : {1.0f, -1.0f}) { const int32_t a = put(m, head, long_ * way, canvas), b = put(m, end, long_ * way, canvas * 0.85f), c = put(m, flap, long_ * way, canvas * 0.95f); face(m, a, b, c); }
		for (const float e : {-1.0f, 0.0f, 1.0f}) { const V3 low = at + long_ * (e * deep) + side * (f(s) * wide), peg = low + side * (f(s) * 0.5f); limb(m, low + V3{0, 0, 0.25f}, peg, 0.01f, 0.01f, 3, {0.4f, 0.35f, 0.25f}); limb(m, peg - V3{0, 0, 0.1f}, peg + V3{0, 0, 0.14f}, 0.025f, 0.02f, 4, oak * 2); }
	}
	for (const float e : {-1.0f, 1.0f}) { limb(m, at + long_ * (e * deep), at + long_ * (e * deep) + V3{0, 0, tall + 0.18f}, 0.045f, 0.035f, 5, oak * 2); }
	block(m, d, at + side * 0.45f + V3{0, 0, 0.08f}, {deep * 0.55f, 0.32f, 0.07f}, turn, {0.25f, 0.1f, 0.07f}, 0.03f);
	block(m, d, at + long_ * (deep + 0.7f) - side * (wide * 0.9f) + V3{0, 0, 0.2f}, {0.3f, 0.2f, 0.2f}, turn + 0.4f, oak * 2, 0.02f);
	return m;
}

void campfire(Work& to, V3 at)
{
	Dice d(static_cast<uint32_t>(at.x * 13 + at.y * 7));
	for (int k = 0; k < 11; ++k) { const float a = Tau * f(k) / 11; block(to.walls, d, at + round(a, 0.85f, 0.1f), {d(0.14f, 0.2f), d(0.16f, 0.24f), 0.15f}, a, rubble * d(0.7f, 1.2f), 0.05f); }
	for (int k = 0; k < 6; ++k) { const float a = Tau * f(k) / 6 + 0.3f; limb(to.walls, at + round(a, 0.6f, 0.05f), at + round(a + 2.9f, 0.08f, 0.55f), 0.07f, 0.05f, 5, oak * 0.7f); }
	for (int k = 0; k < 7; ++k) { const float a = Tau * f(k) / 7; blob(to.glow, d, at + round(a, 0.22f, d(0.3f, 0.45f)), {0.13f, 0.13f, d(0.25f, 0.5f)}, 4, 5, k % 2 ? flame : V3{1, 0.35f, 0.08f}, 0.1f, 1.1f); }
	for (int k = 0; k < 4; ++k) { const float a = Tau * f(k) / 4 + 0.6f; const V3 mid = at + round(a, 2.5f, 0.2f), along = round(a + Tau / 4, 0.8f); limb(to.walls, mid - along, mid + along, 0.2f, 0.18f, 7, oak * 1.6f); }
}

void join(Mesh& to, const Mesh& from)
{
	const int32_t first = static_cast<int32_t>(to.at.size());
	to.at.insert(to.at.end(), from.at.begin(), from.at.end());
	to.out.insert(to.out.end(), from.out.begin(), from.out.end());
	to.colour.insert(to.colour.end(), from.colour.begin(), from.colour.end());
	for (const int32_t i : from.faces) { to.faces.push_back(first + i); }
}

Work ramparts(const TownMap& map)
{
	Work to;
	Dice d(static_cast<uint32_t>(map.w * 7 + map.h));
	auto wall = [&](int x, int y) { return x >= 0 && y >= 0 && x < map.w && y < map.h && map.at(x, y) == Tile::Wall; };
	for (int y = 0; y < map.h; ++y)
	{
		for (int x = 0; x < map.w; ++x)
		{
			if (!wall(x, y)) { continue; }
			const float cx = (f(x) + 0.5f) * kTile, cy = (f(y) + 0.5f) * kTile, top = Street + 5;
			const int sides[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
			int ends = 0;
			for (const auto& s : sides)
			{
				if (wall(x + s[0], y + s[1])) { continue; }
				++ends;
				const V3 out{f(s[0]), f(s[1]), 0}, across{-out.y, out.x, 0};
				const Front w{V3{cx, cy, 0} + out * (kTile / 2) - across * (kTile / 2), across, out, kTile};
				lay(to.walls, w, 0, Street - 0.3f, kTile, 1.1f, 0.22f, rubble * d(0.85f, 1.15f)); lay(to.walls, w, 0, top - 0.7f, kTile, top - 0.35f, 0.25f, pale * 0.8f);
				for (int k = 0; k < 2; ++k) { block(to.walls, d, V3{cx, cy, top + 0.45f} + out * (kTile / 2 - 0.05f) + across * (f(k) - 0.5f), {0.28f, 0.32f, 0.5f}, std::atan2(out.y, out.x), pale * 0.75f, 0.05f); }
			}
			const bool corner = ends == 2 && (wall(x + 1, y) || wall(x - 1, y)) && (wall(x, y + 1) || wall(x, y - 1)), last = ends == 3;
			if (corner || last || (wall(x + 1, y) && wall(x - 1, y) ? x % 24 == 12 && !wall(x, y - 1) : y % 24 == 12 && !wall(x - 1, y))) { turret(to, d, {cx, cy, Street}, corner || last ? 2.3f : 1.7f, corner || last ? 12.5f : 9.5f, mix(pale, rubble, 0.35f), slates, 2); }
		}
	}
	return to;
}

void treeLamp(Work& to, V3 at, uint32_t seed)
{
	Dice d(seed);
	const float long_ = d(0.5f, 1.3f);
	limb(to.walls, at, at + V3{0, 0, long_}, 0.012f, 0.012f, 3, {0.05f, 0.045f, 0.04f});
	lamp(to, at - V3{0, 0, 0.24f}, 0.19f);
}
}  // namespace hz::masonry
