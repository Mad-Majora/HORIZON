#include "HorizonFeast.h"

#include "HorizonClay.h"

#include <algorithm>
#include <cmath>

namespace hz::feast
{
namespace
{
using namespace clay;
using masonry::Street;
using masonry::Work;
constexpr float Board = 3.2f, Apart = 4.3f, Reach = 3.7f;  // a table's length, how far to the next, and the ring of dancers
constexpr float Deep = 2.9f;  // from one row of tables to the next
constexpr int Seats = 6;
const V3 oak{0.1f, 0.062f, 0.036f}, pale{0.24f, 0.16f, 0.09f}, flame{1.0f, 0.62f, 0.25f}, linen{0.6f, 0.55f, 0.45f}, leaf{0.1f, 0.2f, 0.05f}, crust{0.42f, 0.22f, 0.08f};
const V3 dyes[] = {{0.5f, 0.07f, 0.05f}, {0.62f, 0.4f, 0.07f}, {0.08f, 0.17f, 0.42f}, {0.55f, 0.5f, 0.42f}, {0.12f, 0.3f, 0.12f}};
float f(int v) { return static_cast<float>(v); }
/** A block without moss on it. */
void plank(Mesh& m, Dice& d, V3 middle, V3 half, V3 colour, float worn) { block(m, d, middle, half, 0, colour, worn, {0, 0, 1}, 0); }

int boards(const Ground& g) { return std::max(1, static_cast<int>((g.w - 5) / Apart)); }  // along each long side
int rows(const Ground& g) { return g.h > 30 ? 2 : 1; }
int rings(const Ground& g) { return g.h > 30 ? 3 : g.h > 22 ? 2 : 1; }
float ring(int r) { return Reach + 1.8f * f(r); }
int partners(int r) { return 16 + 8 * r; }
float row(const Ground& g) { return g.h / 2 - 1.9f; }
V3 table(const Ground& g, int k)
{
	const int n = boards(g), line = k / n;
	return {g.x + (f(k % n) - f(n - 1) / 2) * Apart, g.y + (line % 2 ? 1.0f : -1.0f) * (row(g) - Deep * f(line / 2)), Street};
}
// Between the tables and the open middle.
V3 post(const Ground& g, int k, int around) { const float a = Tau * (f(k) + 0.5f) / f(around); return {g.x + std::cos(a) * (g.w / 2 - 0.9f), g.y + std::sin(a) * (row(g) - Deep * f(rows(g) - 1) - 1.25f) / std::sin(Tau / 4 - (around % 4 ? 0.0f : Tau / 2 / f(around))), Street}; }
int posts(const Ground& g) { return g.w > 40 ? 12 : 8; }
float mast(const Ground& g) { return g.season == 1 ? 0.0f : 7.2f; }  // nobody hangs flags over a bonfire

/** A rope from one place to another, with flags or lamps along it. */
void rope(Work& to, Dice& d, V3 from, V3 end, bool lamps)
{
	const float length = std::sqrt(dot(end - from, end - from)), sag = length * 0.09f;
	auto at = [&](float t) { return mix(from, end, t) + V3{0, 0, -4 * sag * t * (1 - t)}; };
	constexpr int Steps = 7;
	for (int s = 0; s < Steps; ++s) { limb(to.walls, at(f(s) / Steps), at(f(s + 1) / Steps), 0.012f, 0.012f, 3, oak); }
	const int n = static_cast<int>(length / (lamps ? 2.1f : 0.5f));
	const V3 along = unit(V3{end.x - from.x, end.y - from.y, 0}), out{-along.y, along.x, 0};
	for (int k = 1; k < n; ++k)
	{
		const V3 p = at(f(k) / f(n));
		if (lamps)
		{
			blob(to.glow, d, p + V3{0, 0, -0.24f}, {0.085f, 0.085f, 0.12f}, 3, 6, flame, 0.03f, 1.1f);
			limb(to.walls, p, p + V3{0, 0, -0.14f}, 0.05f, 0.09f, 5, oak);
			continue;
		}
		const V3 dye = dyes[static_cast<size_t>(d(0, 4.99f))] * d(0.85f, 1.15f), blow = out * d(-0.08f, 0.08f);
		for (const float side : {1.0f, -1.0f})
		{
			const int32_t i = put(to.walls, p - along * 0.15f, out * side, dye), j = put(to.walls, p + along * 0.15f, out * side, dye), l = put(to.walls, p + blow + V3{0, 0, -0.36f}, out * side, dye * 0.8f);
			face(to.walls, i, j, l);
		}
	}
}

void spread(Work& to, Dice& d, V3 mid)
{
	plank(to.walls, d, mid + V3{0, 0, 0.76f}, {Board / 2, 0.42f, 0.035f}, pale, 0.02f);
	for (const float x : {-1.2f, 1.2f}) { for (const float y : {-0.28f, 0.28f}) { limb(to.walls, mid + V3{x, y * 1.2f, 0}, mid + V3{x, y * 0.5f, 0.74f}, 0.04f, 0.04f, 4, oak); } }
	for (const float y : {-0.85f, 0.85f})
	{
		plank(to.walls, d, mid + V3{0, y, 0.43f}, {Board / 2, 0.15f, 0.03f}, pale * 0.8f, 0.02f);
		for (const float x : {-1.25f, 1.25f}) { plank(to.walls, d, mid + V3{x, y, 0.2f}, {0.04f, 0.12f, 0.2f}, oak, 0.01f); }
	}
	// A cloth down the middle, and too much to eat on it.
	plank(to.walls, d, mid + V3{0, 0, 0.8f}, {Board / 2 - 0.1f, 0.2f, 0.006f}, linen, 0.0f);
	for (int k = 0; k < 7; ++k)
	{
		const V3 p = mid + V3{-1.35f + 0.45f * f(k), d(-0.12f, 0.12f), 0.8f};
		const float luck = d();
		if (k == 3) { limb(to.walls, p, p + V3{0, 0, 0.2f}, 0.035f, 0.03f, 6, linen); blob(to.glow, d, p + V3{0, 0, 0.25f}, {0.018f, 0.018f, 0.045f}, 3, 4, flame * 1.3f, 0.0f, 1.0f); }
		else if (luck < 0.3f) { blob(to.walls, d, p + V3{0, 0, 0.06f}, {d(0.1f, 0.17f), 0.09f, 0.075f}, 4, 7, crust, 0.08f, 0.9f); }
		else if (luck < 0.55f) { limb(to.walls, p, p + V3{0, 0, 0.06f}, 0.15f, 0.17f, 9, crust * 0.8f); blob(to.walls, d, p + V3{0, 0, 0.06f}, {0.15f, 0.15f, 0.05f}, 3, 9, crust * 1.3f, 0.05f, 1.0f); }
		else if (luck < 0.8f) { for (int a = 0; a < 5; ++a) { blob(to.walls, d, p + round(Tau * f(a) / 5, 0.075f, 0.05f), {0.045f, 0.045f, 0.045f}, 3, 6, a % 2 ? V3{0.5f, 0.06f, 0.03f} : V3{0.4f, 0.45f, 0.08f}, 0.02f, 0.95f); } }
		else { limb(to.walls, p, p + V3{0, 0, 0.24f}, 0.07f, 0.05f, 8, V3{0.3f, 0.2f, 0.13f}); }
	}
	for (int k = 0; k < Seats; ++k) { const V3 p = mid + V3{(f(k % 3) - 1) * 1.0f + 0.16f, k < 3 ? -0.31f : 0.31f, 0.8f}; limb(to.walls, p, p + V3{0, 0, 0.12f}, 0.045f, 0.04f, 7, oak * 1.7f); }
}

void brazier(Work& to, Dice& d, V3 at)
{
	for (int k = 0; k < 3; ++k) { const float a = Tau * f(k) / 3; limb(to.walls, at + round(a, 0.36f), at + round(a + 0.5f, 0.2f, 0.85f), 0.025f, 0.025f, 4, V3{0.05f, 0.045f, 0.045f}); }
	limb(to.walls, at + V3{0, 0, 0.75f}, at + V3{0, 0, 1.0f}, 0.2f, 0.34f, 9, V3{0.06f, 0.05f, 0.045f});
	for (int k = 0; k < 6; ++k) { blob(to.glow, d, at + round(Tau * f(k) / 6, 0.14f, d(1.05f, 1.2f)), {0.09f, 0.09f, d(0.16f, 0.34f)}, 4, 5, k % 2 ? flame : V3{1, 0.35f, 0.08f}, 0.1f, 1.1f); }
}

/** A ring of leaves and flowers about a pole. */
void wreath(Work& to, Dice& d, V3 mid, float reach, V3 blossom)
{
	for (int k = 0; k < 26; ++k)
	{
		const V3 p = mid + round(Tau * f(k) / 26, reach, d(-0.05f, 0.05f));
		blob(to.walls, d, p, {0.13f, 0.13f, 0.1f}, 3, 5, leaf * d(0.7f, 1.3f), 0.25f, 1.0f);
		if (k % 2) { blob(to.walls, d, p + round(Tau * f(k) / 26, 0.09f, 0.06f), {0.06f, 0.06f, 0.05f}, 3, 5, blossom * d(0.8f, 1.15f), 0.15f, 1.0f); }
	}
}

void middle(Work& to, Dice& d, const Ground& g)
{
	const V3 at{g.x, g.y, Street};
	if (g.season == 1)  // Midsummer: a bonfire taller than anybody
	{
		for (int k = 0; k < 16; ++k) { const float a = Tau * f(k) / 16; limb(to.walls, at + round(a, d(1.0f, 1.3f)), at + round(a + d(-0.5f, 0.5f), 0.12f, d(2.2f, 3.1f)), 0.085f, 0.05f, 5, oak * d(0.8f, 1.6f)); }
		for (int k = 0; k < 22; ++k) { const float a = d(0, Tau), r = d(0, 0.75f), z = d(0.3f, 2.9f); blob(to.glow, d, at + round(a, r * (1 - z / 4), z), {d(0.16f, 0.3f), d(0.16f, 0.3f), d(0.4f, 0.9f)}, 4, 6, k % 3 ? flame : V3{1, 0.3f, 0.06f}, 0.12f, 1.1f); }
		return;
	}
	const float high = mast(g);
	limb(to.walls, at, at + V3{0, 0, high}, 0.13f, 0.08f, 8, pale);
	if (g.season == 0)  // the Blossom Fair: ribbons from a crown of flowers
	{
		wreath(to, d, at + V3{0, 0, high - 0.7f}, 0.9f, {0.85f, 0.5f, 0.55f});
		wreath(to, d, at + V3{0, 0, high - 0.1f}, 0.35f, {0.85f, 0.8f, 0.7f});
		for (int k = 0; k < 12; ++k)
		{
			const float a = Tau * f(k) / 12;
			const V3 top = at + round(a, 0.9f, high - 0.75f), low = at + round(a + 0.25f, 2.7f, 1.3f), side = round(a + Tau / 4, 0.035f), dye = dyes[static_cast<size_t>(k % 5)] * 1.2f;
			for (int s = 0; s < 5; ++s)
			{
				auto p = [&](int q) { const float t = f(q) / 5; return mix(top, low, t) + V3{0, 0, -1.4f * t * (1 - t)}; };
				for (const float way : {1.0f, -1.0f}) { quad(to.walls, p(s) - side, p(s) + side, p(s + 1) + side, p(s + 1) - side, round(a, way, 0.4f * way), dye); }
			}
		}
		return;
	}
	// Harvest Home: the last sheaf, tied to look like somebody, and everything that came out of the ground.
	const V3 straw{0.5f, 0.34f, 0.1f};
	for (int k = 0; k < 40; ++k) { const float a = Tau * f(k) / 40, r = d(0.3f, 1.15f); limb(to.walls, at + round(a, r, 0.15f), at + round(a + 0.3f, 0.13f, d(2.2f, 2.5f)), 0.07f, 0.04f, 4, straw * d(0.7f, 1.2f)); }
	for (int k = 0; k < 22; ++k) { const float a = Tau * f(k) / 22; limb(to.walls, at + round(a, 0.12f, 2.35f), at + round(a, d(0.35f, 0.6f), d(3.1f, 3.5f)), 0.05f, 0.03f, 4, straw * d(0.9f, 1.3f)); }
	for (const float side : {-1.0f, 1.0f}) { for (int k = 0; k < 7; ++k) { limb(to.walls, at + V3{0, 0, 2.95f}, at + V3{side * d(1.2f, 1.5f), d(-0.15f, 0.15f), d(3.2f, 3.6f)}, 0.07f, 0.03f, 4, straw * d(0.8f, 1.2f)); } }
	blob(to.walls, d, at + V3{0, 0, 3.75f}, {0.34f, 0.34f, 0.42f}, 6, 9, straw * 1.2f, 0.08f, 1.0f);
	limb(to.walls, at + V3{0, 0, 2.28f}, at + V3{0, 0, 2.45f}, 0.24f, 0.24f, 9, dyes[0]);
	wreath(to, d, at + V3{0, 0, 4.05f}, 0.38f, {0.7f, 0.3f, 0.05f});
	for (int k = 0; k < 17; ++k)
	{
		const float a = Tau * f(k) / 17, big = d(0.13f, 0.27f);
		blob(to.walls, d, at + round(a, 1.45f + d(-0.12f, 0.15f), big * 0.75f), {big, big, big * 0.78f}, 5, 9, k % 4 == 3 ? V3{0.25f, 0.3f, 0.08f} : V3{0.62f, 0.24f, 0.04f} * d(0.8f, 1.1f), 0.06f, 0.95f);
	}
}
}

Work dress(const Ground& g)
{
	Work to;
	Dice d(g.seed * 17 + static_cast<uint32_t>(g.season));
	middle(to, d, g);
	for (int k = 0; k < boards(g) * rows(g) * 2; ++k) { spread(to, d, table(g, k)); }
	const int around = posts(g);
	const float high = 4.1f;
	for (int k = 0; k < around; ++k)
	{
		const V3 p = post(g, k, around), q = post(g, k + 1, around), up{0, 0, high};
		limb(to.walls, p, p + up * 1.06f, 0.075f, 0.055f, 6, oak * 1.5f);
		wreath(to, d, p + up * 0.97f, 0.16f, g.season == 2 ? V3{0.7f, 0.3f, 0.05f} : V3{0.8f, 0.6f, 0.5f});
		rope(to, d, p + up, q + up, k % 2 == 0);
		if (mast(g) > 0) { rope(to, d, p + up, V3{g.x, g.y, Street + mast(g) - 0.3f}, k % 2 != 0); }
	}
	for (const Light& l : lights(g)) { if (l.fire && l.strong < 10) { brazier(to, d, {l.at.x, l.at.y, Street}); } }
	return to;
}

std::vector<Box> solid(const Ground& g)
{
	std::vector<Box> all;
	for (int k = 0; k < boards(g) * rows(g) * 2; ++k) { const V3 m = table(g, k); all.push_back({m + V3{-Board / 2, -0.98f, 0}, m + V3{Board / 2, 0.98f, 0.78f}}); }
	const float r = g.season == 0 ? 0.15f : 1.2f;
	all.push_back({V3{g.x - r, g.y - r, Street}, V3{g.x + r, g.y + r, Street + 3}});
	return all;
}

std::vector<Light> lights(const Ground& g)
{
	std::vector<Light> all;
	all.push_back(g.season == 1 ? Light{{g.x, g.y, Street + 2.2f}, 30, true} : Light{{g.x, g.y, Street + 5}, 30, false});
	for (const float x : {-1.0f, 1.0f}) { for (const float y : {-1.0f, 1.0f}) { all.push_back({{g.x + x * (g.w / 2 - 2.6f), g.y + y * (row(g) - Deep * f(rows(g) - 1) - 2.0f), Street + 1.25f}, 9, true}); } }
	// The lamps on every other post give the crowd its light.
	const int around = posts(g);
	for (int i = 0; i < around; i += std::max(1, around / 4)) { const V3 p = post(g, i, around); all.push_back({{p.x, p.y, Street + 2.6f}, 13, false}); }
	return all;
}

std::vector<V3> spots(const Ground& g)
{
	std::vector<V3> all;
	const int around = posts(g);
	const float wide = g.w / 2 - 1.3f, deep = row(g) - f(rows(g) - 1) * Deep - 1.5f, in = ring(rings(g) - 1) + 1.1f;
	const std::vector<Light> fires = lights(g);
	Dice d(g.seed * 5 + 3);
	float apart = 1.1f;
	for (int k = 0; k < 9000 && all.size() < 700; ++k)
	{
		if (k % 1000 == 999) { apart *= 0.86f; }  // first loosely, then into whatever gaps are left
		const V3 p{g.x + d(-wide, wide), g.y + d(-deep, deep), Street};
		auto near = [&](V3 q, float reach) { return (p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) < reach * reach; };
		const float off = std::sqrt((p.x - g.x) * (p.x - g.x) + (p.y - g.y) * (p.y - g.y)) - in;
		if (off < 0 || d() * 14 < off - 2) { continue; }  // the closer to the dancing, the thicker the crowd
		bool clear = true;
		for (int i = 0; i < around && clear; ++i) { clear = !near(post(g, i, around), 0.45f); }
		for (size_t i = 1; i < fires.size() && clear; ++i) { clear = !fires[i].fire || !near(fires[i].at, 0.9f); }
		for (size_t i = 0; i < all.size() && clear; ++i) { clear = !near(all[i], std::max(0.58f, apart * (0.8f + 0.03f * off))); }
		if (clear) { all.push_back(p); }
	}
	return all;
}

Guest guest(const Ground& g, const std::vector<V3>& room, int which, float seconds)
{
	const int tables = boards(g) * rows(g) * 2, seats = tables * Seats, seated = std::min(seats, (which + 2) / 3);  // how many before this one have sat down
	if (which % 3 == 0 && which / 3 < seats)
	{
		// Spread over the tables, rather than filling one after another.
		const int k = which / 3, n = k / tables;
		const V3 m = table(g, tables % 7 ? k * 7 % tables : k % tables);
		const bool near = n % 2 == 0;
		return {m + V3{(f(n % 3) - 1) * 1.0f, near ? -0.85f : 0.85f, 0}, near ? Tau / 4 : -Tau / 4, Part::Sit};
	}
	const int rest = which - seated;
	int dancer = rest / 2, all = 0;
	for (int r = 0; r < rings(g); ++r) { all += partners(r); }
	if (rest % 2 == 0 && dancer < all)
	{
		int r = 0;
		while (dancer >= partners(r)) { dancer -= partners(r); ++r; }
		// Each ring goes the other way from the one inside it.
		const float a = Tau * f(dancer) / f(partners(r)) + (r % 2 ? -1.0f : 1.0f) * seconds / ring(r);
		return {V3{g.x, g.y, Street} + round(a, ring(r)), a + Tau / 2, Part::Dance};
	}
	if (room.empty()) { return {{g.x, g.y + Reach + 1, Street}, 0, Part::Watch}; }
	const size_t n = static_cast<size_t>(rest - std::min(all, (rest + 1) / 2));
	const V3 p = room[n % room.size()];
	return {p, std::atan2(g.y - p.y, g.x - p.x), Part::Watch};
}
}
