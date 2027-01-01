#include "HorizonCountry.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace hz
{
namespace
{
constexpr float Tau = 6.2831853f, Reach = 130.0f;  // how far from a river or road its bank or bed is felt

float mix(float a, float b, float t) { return a + (b - a) * t; }
float ease(float from, float to, float v) { float t = (v - from) / (to - from); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
size_t idx(int i) { return static_cast<size_t>(i); }

float corner(uint64_t seed, int x, int y)
{
	uint64_t v = seed + static_cast<uint64_t>(static_cast<uint32_t>(x)) * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(static_cast<uint32_t>(y)) * 0xC2B2AE3D27D4EB4Full;
	v ^= v >> 31; v *= 0xBF58476D1CE4E5B9ull; v ^= v >> 29;
	return static_cast<float>(v >> 40) / 16777216.0f;
}
float bumps(uint64_t seed, float x, float y)
{
	const float fx0 = std::floor(x), fy0 = std::floor(y);
	const int ix = static_cast<int>(fx0), iy = static_cast<int>(fy0);
	float fx = x - fx0, fy = y - fy0;
	fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10); fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
	return mix(mix(corner(seed, ix, iy), corner(seed, ix + 1, iy), fx), mix(corner(seed, ix, iy + 1), corner(seed, ix + 1, iy + 1), fx), fy) * 2 - 1;
}
float rough(uint64_t seed, float x, float y, int layers)
{
	float sum = 0, part = 0.5f;
	for (int i = 0; i < layers; ++i)
	{
		sum += bumps(seed + static_cast<uint64_t>(i) * 101, x, y) * part;
		const float tx = x * 1.62f + y * 1.21f; y = y * 1.62f - x * 1.21f; x = tx; part *= 0.5f;  // turned each time, so no grid shows
	}
	return sum;
}

// Takes the square corners out of a path that went from cell to cell.
void evened(Country::Line& line, int times)
{
	for (int k = 0; k < times; ++k)
	{
		const Country::Line was = line;
		for (size_t i = 1; i + 1 < line.size(); ++i) { line[i].x = (was[i - 1].x + was[i].x * 2 + was[i + 1].x) / 4; line[i].y = (was[i - 1].y + was[i].y * 2 + was[i + 1].y) / 4; }
	}
}

Country::Line softened(Country::Line in, int times)
{
	for (int k = 0; k < times && in.size() > 2; ++k)
	{
		Country::Line out{in.front()};
		for (size_t i = 0; i + 1 < in.size(); ++i)
		{
			auto at = [&](float t) { const Country::Point &a = in[i], &b = in[i + 1]; return Country::Point{mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t), mix(a.half, b.half, t)}; };
			out.push_back(at(0.25f)); out.push_back(at(0.75f));
		}
		out.push_back(in.back());
		in = std::move(out);
	}
	return in;
}

Country::Line spaced(const Country::Line& in, float step)
{
	if (in.size() < 2) { return in; }
	Country::Line out{in.front()};
	float carry = 0;
	for (size_t i = 0; i + 1 < in.size(); ++i)
	{
		const Country::Point &a = in[i], &b = in[i + 1];
		const float len = std::hypot(b.x - a.x, b.y - a.y);
		float at = step - carry;
		for (; at < len; at += step) { const float t = at / len; out.push_back({mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t), mix(a.half, b.half, t)}); }
		carry = len - (at - step);
	}
	out.push_back(in.back());
	return out;
}
}  // namespace

Country::Country(const Region& region, int home, float metresPerCell) : map_(region.map()), scale_(metresPerCell)
{
	seed_ = 0x4C414E44u;
	for (uint8_t h : map_.height) { seed_ = seed_ * 1099511628211ull + h; }
	const Site& here = region.sites()[idx(home)];
	const TownMap& ours = region.town(home).map();
	centreX_ = static_cast<float>(here.x) + 0.5f; centreY_ = static_cast<float>(here.y) + 0.5f;
	offsetX_ = static_cast<float>(ours.w) * kTile / 2; offsetY_ = static_cast<float>(ours.h) * kTile / 2;
	left = place({0, 0}).x; top = place({0, 0}).y; size = static_cast<float>(map_.n) * scale_;
	rise_ = 4.5f * scale_ / 255.0f;  // the highest peaks stand this many cells above the lowest sea bed
	sea = 0.2f * 255.0f * rise_;

	for (int i = 0; i < region.size(); ++i)
	{
		const Site& s = region.sites()[idx(i)];
		const TownMap& m = region.town(i).map();
		Settlement t;
		t.w = static_cast<float>(m.w) * kTile; t.h = static_cast<float>(m.h) * kTile;
		const Vec2 c = place({static_cast<float>(s.x) + 0.5f, static_cast<float>(s.y) + 0.5f});
		t.x = c.x - t.w / 2; t.y = c.y - t.h / 2;
		t.inner = std::hypot(t.w, t.h) / 2 + 12; t.outer = t.inner + 190;
		// The middle of what is there, so that the ground is neither dug out nor heaped up much.
		float sum = 0;
		for (int k = 0; k < 16; ++k) { const float a = Tau * static_cast<float>(k) / 16; sum += natural(c.x + std::cos(a) * t.inner, c.y + std::sin(a) * t.inner); }
		t.level = std::max((sum + natural(c.x, c.y) * 4) / 20, sea + 3.5f);
		settlements.push_back(t);
	}
	base_ = settlements[idx(home)].level + Street;
	sea -= base_;
	for (Settlement& t : settlements) { t.level -= base_ - Street; }  // now the height of its ground floors
	traceRivers();
	townStreams(region);
	traceRoads(region);
	placeLandmarks(region);
}

// The simulation's heights, smoothly joined, with detail of its own: gentle on the plains, ragged in the mountains.
float Country::natural(float x, float y) const
{
	const float gx = (x - left) / scale_ - 0.5f, gy = (y - top) / scale_ - 0.5f, fx = std::floor(gx), fy = std::floor(gy), u = gx - fx, v = gy - fy;
	auto weigh = [](float t, float w[4]) { const float s = 1 - t; w[0] = s * s * s / 6; w[1] = (3 * t * t * t - 6 * t * t + 4) / 6; w[2] = (3 * s * s * s - 6 * s * s + 4) / 6; w[3] = t * t * t / 6; };
	float wx[4], wy[4], h = 0;
	weigh(u, wx); weigh(v, wy);
	const int n = map_.n;
	for (int j = 0; j < 4; ++j)
	{
		const int cy = std::clamp(static_cast<int>(fy) + j - 1, 0, n - 1);
		for (int i = 0; i < 4; ++i) { h += wx[i] * wy[j] * static_cast<float>(map_.height[idx(cy * n + std::clamp(static_cast<int>(fx) + i - 1, 0, n - 1))]); }
	}
	const float part = h / 255.0f, wild = ease(0.5f, 0.85f, part), dry = ease(0.17f, 0.26f, part), hilly = ease(0.34f, 0.55f, part);
	const float bx = x + rough(seed_ + 6, x / 160, y / 160, 3) * 90, by = y + rough(seed_ + 7, x / 160, y / 160, 3) * 90;
	const float ridge = std::max(0.0f, 1 - std::fabs(rough(seed_ + 5, (bx * 0.8f + by * 0.6f) / 260, (by * 0.8f - bx * 0.6f) / 260, 3)) * 2);
	// Great crests that carry the skyline, with small ridges running down from them.
	const float crest = std::max(0.0f, 1 - std::fabs(rough(seed_ + 8, (bx * 0.6f - by * 0.8f) / 900, (by * 0.6f + bx * 0.8f) / 900, 3)) * 2.2f);
	float z = h * rise_ + wild * wild * (110 + crest * crest * 360 + ridge * ridge * 60) + dry * rough(seed_, x / 120, y / 120, 5) * mix(5, 26, wild);
	// Old layers of rock: shelves of grass with cliffs between them, in some places and not in others.
	const float layered = ease(-0.05f, 0.22f, rough(seed_ + 11, x / 520, y / 520, 2)) * hilly;
	if (layered > 0)
	{
		const float thick = mix(13, 26, wild), tilt = rough(seed_ + 12, x / 300, y / 300, 2) * 22 + rough(seed_ + 13, x / 40, y / 40, 3) * 5;
		const float s = (z + tilt) / thick, floor = std::floor(s), up = s - floor;
		z = mix(z, (floor + up * 0.25f + 0.75f * ease(0.36f, 0.6f, up)) * thick - tilt, layered);
	}
	// Lone crags that stand out of the fields.
	const float crag = rough(seed_ + 14, bx / 105, by / 105, 3), some = ease(0.0f, 0.25f, rough(seed_ + 15, x / 700, y / 700, 2)) * dry * (1 - wild);
	z += some * (ease(0.25f, 0.32f, crag) * 6 + ease(0.33f, 0.4f, crag + rough(seed_ + 16, x / 22, y / 22, 2) * 0.05f) * 9 + ease(0.42f, 0.5f, crag) * 10);
	return z - base_ + dry * rough(seed_ + 9, x / 11, y / 11, 2) * mix(0.15f, 0.9f, wild);
}

float Country::settled(float x, float y) const
{
	float z = natural(x, y);
	for (const Settlement& t : settlements)
	{
		const float d = std::hypot(x - t.x - t.w / 2, y - t.y - t.h / 2);
		if (d < t.outer) { z = mix(t.level - Street - 0.03f, z, ease(t.inner, t.outer, d)); }
	}
	return z;
}

void Country::lay(Index& index, const Line& line) const
{
	if (index.cells.empty()) { index.n = map_.n; index.cells.resize(idx(map_.n * map_.n)); }
	for (size_t i = 0; i + 1 < line.size(); ++i)
	{
		const Point &a = line[i], &b = line[i + 1];
		const Bit bit{a.x, a.y, b.x, b.y, a.z, b.z, a.half, b.half};
		auto cell = [&](float v, float from) { return std::clamp(static_cast<int>(std::floor((v - from) / scale_)), 0, index.n - 1); };
		for (int cy = cell(std::min(a.y, b.y) - Reach, top); cy <= cell(std::max(a.y, b.y) + Reach, top); ++cy)
		{
			for (int cx = cell(std::min(a.x, b.x) - Reach, left); cx <= cell(std::max(a.x, b.x) + Reach, left); ++cx) { index.cells[idx(cy * index.n + cx)].push_back(bit); }
		}
	}
}

Country::Near Country::nearest(const Index& index, float x, float y) const
{
	Near out;
	const int cx = static_cast<int>(std::floor((x - left) / scale_)), cy = static_cast<int>(std::floor((y - top) / scale_));
	if (index.cells.empty() || cx < 0 || cy < 0 || cx >= index.n || cy >= index.n) { return out; }
	float best = 1e9f;
	for (const Bit& s : index.cells[idx(cy * index.n + cx)])
	{
		const float dx = s.bx - s.ax, dy = s.by - s.ay, len = dx * dx + dy * dy;
		float t = len > 0 ? ((x - s.ax) * dx + (y - s.ay) * dy) / len : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
		const float px = x - s.ax - dx * t, py = y - s.ay - dy * t, d = std::sqrt(px * px + py * py), half = mix(s.ah, s.bh, t);
		if (d - half < best) { best = d - half; out.d = d; out.z = mix(s.az, s.bz, t); out.half = half; }
	}
	return out;
}

// Rivers and passing roads go round a settlement, never through it.
void Country::around(Line& line, int skipFirst, int skipLast) const
{
	for (size_t s = 0; s < settlements.size(); ++s)
	{
		if (static_cast<int>(s) == skipFirst || static_cast<int>(s) == skipLast) { continue; }
		const Settlement& t = settlements[s];
		const float cx = t.x + t.w / 2, cy = t.y + t.h / 2, r = t.inner + 28;
		Line out;
		float before = 0;
		bool inside = false;
		for (const Point& p : line)
		{
			const float d = std::hypot(p.x - cx, p.y - cy);
			if (d >= r) { out.push_back(p); inside = false; continue; }
			const float a = std::atan2(p.y - cy, p.x - cx);
			if (inside)
			{
				float turn = std::remainder(a - before, Tau);
				const int steps = static_cast<int>(std::fabs(turn) / 0.12f);
				for (int k = 1; k <= steps; ++k) { const float b = before + turn * static_cast<float>(k) / static_cast<float>(steps + 1); out.push_back({cx + std::cos(b) * r, cy + std::sin(b) * r, p.z, p.half}); }
			}
			out.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r, p.z, p.half});
			before = a; inside = true;
		}
		line = std::move(out);
	}
}

void Country::traceRivers()
{
	const int n = map_.n;
	const int kX[4] = {1, 0, -1, 0}, kY[4] = {0, 1, 0, -1};
	std::vector<int> down(idx(n * n), -2), order;  // -2 not reached, -1 flows into the sea
	auto river = [&](int c) { return map_.land[idx(c)] == Land::River; };
	for (int c = 0; c < n * n; ++c)
	{
		if (!river(c)) { continue; }
		for (int k = 0; k < 4; ++k) { const int x = c % n + kX[k], y = c / n + kY[k]; if (x >= 0 && y >= 0 && x < n && y < n && map_.at(x, y) == Land::Sea) { down[idx(c)] = y * n + x; } }
		if (down[idx(c)] >= 0) { order.push_back(c); }
	}
	for (size_t i = 0; i < order.size(); ++i)
	{
		const int c = order[i];
		for (int k = 0; k < 4; ++k)
		{
			const int x = c % n + kX[k], y = c / n + kY[k], q = y * n + x;
			if (x < 0 || y < 0 || x >= n || y >= n || !river(q) || down[idx(q)] != -2) { continue; }
			down[idx(q)] = c; order.push_back(q);
		}
	}
	std::vector<bool> fed(idx(n * n), false), drawn(idx(n * n), false);
	for (int c : order) { fed[idx(down[idx(c)])] = true; }
	std::vector<float> level(idx(n * n), -1e9f);
	// Longest first, so that smaller streams join a river that is already there.
	for (size_t i = order.size(); i-- > 0;)
	{
		if (fed[idx(order[i])]) { continue; }
		std::vector<int> path;
		for (int c = order[i]; c >= 0; c = down[idx(c)]) { path.push_back(c); if (map_.land[idx(c)] == Land::Sea || drawn[idx(c)]) { break; } }
		if (path.size() < 4) { continue; }
		Line line;
		for (int c : path)
		{
			const Vec2 p = place({static_cast<float>(c % n) + 0.5f, static_cast<float>(c / n) + 0.5f});
			const float a = corner(seed_ + 77, c % n, c / n) * Tau, off = drawn[idx(c)] ? 0 : scale_ * 0.3f;
			line.push_back({p.x + std::cos(a) * off, p.y + std::sin(a) * off, 0, 2.5f + 1.7f * static_cast<float>(map_.flow[idx(c)])});
			drawn[idx(c)] = true;
		}
		line.front().half = 1.2f;
		evened(line, 3);
		around(line, -1, -1);
		line = spaced(softened(spaced(line, 25), 3), 8);
		// Water never runs uphill: go from the mouth to the spring and only ever climb.
		std::reverse(line.begin(), line.end());
		const Near joins = nearest(riverIndex_, line.front().x, line.front().y);
		float z = joins.d < 40 ? joins.z : sea;
		for (Point& p : line)
		{
			float low = 1e9f;
			for (int k = 0; k < 8; ++k) { const float a = Tau * static_cast<float>(k) / 8; low = std::min(low, settled(p.x + std::cos(a) * (p.half + 9), p.y + std::sin(a) * (p.half + 9))); }
			z = std::max(z, std::min(low - 0.9f, z + 2.2f)); p.z = z;
		}
		lay(riverIndex_, line);
		rivers.push_back(std::move(line));
	}
}

// Every settlement's own map has a stream that stops at the map's edge. Carry it on a little way into a pond.
void Country::townStreams(const Region& region)
{
	for (int i = 0; i < region.size(); ++i)
	{
		const TownMap& m = region.town(i).map();
		const Settlement& t = settlements[idx(i)];
		for (int side = 0; side < 4; ++side)
		{
			const int length = side < 2 ? m.w : m.h;
			for (int a = 0; a < length;)
			{
				auto wet = [&](int k) { return m.at(side < 2 ? k : side == 2 ? 0 : m.w - 1, side >= 2 ? k : side == 0 ? 0 : m.h - 1) == Tile::Water; };
				if (!wet(a)) { ++a; continue; }
				int b = a; while (b < length && wet(b)) { ++b; }
				const float mid = static_cast<float>(a + b) / 2 * kTile, half = static_cast<float>(b - a) / 2 * kTile;
				const float ox = side == 2 ? -1.0f : side == 3 ? 1.0f : 0, oy = side == 0 ? -1.0f : side == 1 ? 1.0f : 0;
				const float ex = t.x + (side < 2 ? mid : side == 2 ? 0 : t.w), ey = t.y + (side >= 2 ? mid : side == 0 ? 0 : t.h);
				Line line;
				if (b - a > 14)
				{
					// The stream runs along the edge here, so its far bank lies just outside.
					const float x0 = side < 2 ? t.x + static_cast<float>(a) * kTile : ex, y0 = side < 2 ? ey : t.y + static_cast<float>(a) * kTile, len = half * 2;
					for (int k = 0; k <= 16; ++k)
					{
						const float f = static_cast<float>(k) / 16, wide = 2 + 7 * std::sin(f * Tau / 2);
						line.push_back({x0 + (side < 2 ? f * len : 0), y0 + (side < 2 ? 0 : f * len), t.level - Street - 0.12f, wide});
					}
				}
				else for (int k = -2; k <= 12; ++k)
				{
					const float f = static_cast<float>(k), bend = k > 0 ? std::sin(f * 0.45f) * 7 * std::min(1.0f, f / 4) : 0;
					line.push_back({ex + ox * f * 8 + oy * bend, ey + oy * f * 8 + ox * bend, t.level - Street - 0.12f, k < 8 ? half : half * (1 + static_cast<float>(k - 7) * 0.22f)});
				}
				lay(riverIndex_, line);
				rivers.push_back(std::move(line));
				a = b;
			}
		}
	}
}

void Country::traceRoads(const Region& region)
{
	const int n = map_.n;
	// Where each settlement's own streets run off the edge of its map.
	struct Exit { float x, y, ox, oy; };
	std::vector<std::vector<Exit>> exits(settlements.size());
	for (int i = 0; i < region.size(); ++i)
	{
		const TownMap& m = region.town(i).map();
		const Settlement& t = settlements[idx(i)];
		for (int side = 0; side < 4; ++side)
		{
			const int length = side < 2 ? m.w : m.h;
			for (int a = 0; a < length;)
			{
				auto road = [&](int k) { return m.at(side < 2 ? k : side == 2 ? 0 : m.w - 1, side >= 2 ? k : side == 0 ? 0 : m.h - 1) == Tile::Road; };
				if (!road(a)) { ++a; continue; }
				int b = a; while (b < length && road(b)) { ++b; }
				const float mid = static_cast<float>(a + b) / 2 * kTile;
				exits[idx(i)].push_back({t.x + (side < 2 ? mid : side == 2 ? 0 : t.w), t.y + (side >= 2 ? mid : side == 0 ? 0 : t.h), side == 2 ? -1.0f : side == 3 ? 1.0f : 0, side == 0 ? -1.0f : side == 1 ? 1.0f : 0});
				a = b;
			}
		}
	}
	for (const Road& r : region.roads())
	{
		Line line;
		for (int32_t c : r.cells) { const Vec2 p = place({static_cast<float>(c % n) + 0.5f, static_cast<float>(c / n) + 0.5f}); line.push_back({p.x + bumps(seed_ + 51, p.x / 330, p.y / 330) * 45, p.y + bumps(seed_ + 52, p.x / 330, p.y / 330) * 45, 0, 2.4f}); }
		evened(line, 2);
		around(line, r.a, r.b);
		// Replace each end, inside the settlement, with a way round to the nearest of its own streets.
		for (int end = 0; end < 2; ++end)
		{
			const size_t site = idx(end == 0 ? r.a : r.b);
			const Settlement& t = settlements[site];
			const float cx = t.x + t.w / 2, cy = t.y + t.h / 2, ring = t.inner + 14;
			if (end == 1) { std::reverse(line.begin(), line.end()); }
			size_t first = 0;
			while (first + 1 < line.size() && std::hypot(line[first].x - cx, line[first].y - cy) < ring + 10) { ++first; }
			line.erase(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(first));
			if (!exits[site].empty())
			{
				const float a = std::atan2(line.front().y - cy, line.front().x - cx);
				const Exit* best = nullptr;
				float least = 1e9f;
				for (const Exit& e : exits[site]) { const float turn = std::fabs(std::remainder(std::atan2(e.y - cy, e.x - cx) - a, Tau)); if (turn < least) { least = turn; best = &e; } }
				const float out = std::atan2(best->y + best->oy * 20 - cy, best->x + best->ox * 20 - cx), turn = std::remainder(a - out, Tau);
				Line lead{{best->x - best->ox * 2, best->y - best->oy * 2, 0, 2.4f}, {best->x + best->ox * 20, best->y + best->oy * 20, 0, 2.4f}};
				const int steps = static_cast<int>(std::fabs(turn) / 0.15f);
				for (int k = 1; k <= steps; ++k) { const float b = out + turn * static_cast<float>(k) / static_cast<float>(steps + 1); lead.push_back({cx + std::cos(b) * ring, cy + std::sin(b) * ring, 0, 2.4f}); }
				line.insert(line.begin(), lead.begin(), lead.end());
			}
			if (end == 1) { std::reverse(line.begin(), line.end()); }
		}
		line = spaced(softened(spaced(line, 30), 3), 6);
		std::vector<float> z;
		for (const Point& p : line)
		{
			const Near river = nearest(riverIndex_, p.x, p.y);
			float at = banked(p.x, p.y, river);
			if (river.d < river.half + 14) { at = std::max(at, river.z + 1.5f); }
			z.push_back(at);
		}
		// Even out the bumps, but keep the ends where the streets are.
		for (int pass = 0; pass < 30; ++pass) { for (size_t i = 1; i + 1 < z.size(); ++i) { z[i] = (z[i - 1] + z[i] * 2 + z[i + 1]) / 4; } }
		for (size_t i = 0; i < line.size(); ++i) { line[i].z = z[i]; }
		std::vector<bool> fixed(line.size(), false);
		fixed.front() = fixed.back() = true;
		// A bridge for every stretch over water.
		for (size_t i = 1; i + 1 < line.size(); ++i)
		{
			const Near river = nearest(riverIndex_, line[i].x, line[i].y);
			if (river.d >= river.half + 1) { continue; }
			size_t j = i;
			float high = -1e9f;
			while (j + 1 < line.size()) { const Near w = nearest(riverIndex_, line[j].x, line[j].y); if (w.d >= w.half + 1) { break; } high = std::max(high, w.z); ++j; }
			const size_t from = i > 1 ? i - 2 : 0, to = std::min(j + 1, line.size() - 1);
			const Point &a = line[from], &b = line[to];
			const float deck = std::max(high + 1.1f, (a.z + b.z) / 2);
			for (size_t k = from; k <= to; ++k) { line[k].z = deck; fixed[k] = true; }
			const float bx = (a.x + b.x) / 2, by = (a.y + b.y) / 2;
			bool have = false;
			for (const Bridge& o : bridges) { have |= std::hypot(o.x - bx, o.y - by) < 25; }
			if (!have) { bridges.push_back({bx, by, deck, std::atan2(b.y - a.y, b.x - a.x), std::hypot(b.x - a.x, b.y - a.y) + 2, 5.2f}); }
			i = j;
		}
		// Nothing steeper than a cart could climb: halfway between filling every hollow and digging out every rise.
		// Bridges and ends stay where they are, and the road near them goes no further from them than it can climb.
		std::vector<float> filled(line.size()), dug(line.size()), high(line.size(), 1e9f), low(line.size(), -1e9f);
		for (size_t i = 0; i < line.size(); ++i) { filled[i] = dug[i] = line[i].z; if (fixed[i]) { high[i] = low[i] = line[i].z; } }
		auto pass = [&](size_t from, size_t to)
		{
			const float most = 0.34f * std::hypot(line[from].x - line[to].x, line[from].y - line[to].y);
			filled[to] = std::max(filled[to], filled[from] - most); dug[to] = std::min(dug[to], dug[from] + most);
			high[to] = std::min(high[to], high[from] + most); low[to] = std::max(low[to], low[from] - most);
		};
		for (size_t i = 1; i < line.size(); ++i) { pass(i - 1, i); }
		for (size_t i = line.size() - 1; i-- > 0;) { pass(i + 1, i); }
		for (size_t i = 0; i < line.size(); ++i) { line[i].z = std::max(low[i], std::min(high[i], (filled[i] + dug[i]) / 2)); }
		lay(roadIndex_, line);
		roads.push_back(std::move(line));
	}
}

float Country::banked(float x, float y, const Near& river) const
{
	float z = settled(x, y);
	const float out = river.d - river.half;
	if (out < 60) { z = mix(std::clamp(z, river.z + 0.35f, river.z + 0.35f + std::max(0.0f, out) * 0.3f), z, ease(5, 60, out)); }
	return z;
}

// The simulation says which map cell each landmark stands in. This finds the best spot there and makes room for it.
void Country::placeLandmarks(const Region& region)
{
	using K = LandmarkKind;
	//                          ruin spears bones rest watch horn needles arch falls elder table stack star wood terraces ring stair giant colossus beacon bell span tomb harp lantern
	constexpr float Flat[] = {44, 32, 40, 14, 34, 42, 26, 30, 42, 16, 44, 0, 44, 46, 30, 26, 16, 22, 17, 12, 10, 0, 28, 12, 30};
	static_assert(std::size(Flat) >= static_cast<size_t>(kLandmarkKinds));
	std::vector<Landmark> found;
	for (const hz::Landmark& m : region.landmarks())
	{
		const Vec2 about = place({static_cast<float>(m.x) + 0.5f, static_cast<float>(m.y) + 0.5f});
		const bool grows = m.kind == K::Horn || m.kind == K::Needles || m.kind == K::Elder || m.kind == K::Stack || m.kind == K::Arch || m.kind == K::Colossus || m.kind == K::Watch;
		Landmark l;
		l.kind = static_cast<int>(m.kind); l.look = m.look; l.ruined = m.ruined; l.reach = landmarkReach(m.reach) * scale_;
		l.size = (grows ? 1 + 0.2f * static_cast<float>(m.reach) : 1.0f) * (m.kind == K::Colossus ? 1.7f : m.kind == K::Elder || m.kind == K::Watch || m.kind == K::Beacon ? 1.3f : 1.0f);  // these have to rise above the woods
		l.flat = Flat[l.kind] * l.size;
		l.turn = corner(seed_ + 61, m.id, m.look) * Tau;
		const bool wet = m.kind == K::Span || m.kind == K::Falls, sea_ = m.kind == K::Stack;
		float best = -1e9f;
		for (int k = 0; k < 120; ++k)
		{
			const float a = static_cast<float>(k) * 2.39996f, r = (wet ? 150.0f : 62.0f) * std::sqrt(static_cast<float>(k) / 120), x = about.x + std::cos(a) * r, y = about.y + std::sin(a) * r, z = graded(x, y);
			const float road = toRoad(x, y), water = toWater(x, y), town = toSettlement(x, y);
			if (m.kind == K::Span)
			{
				if (water < 0 && town > 40 && -r > best) { best = -r; l.x = x; l.y = y; }
				continue;
			}
			float uneven = 0, about8 = 0;
			for (int e = 0; e < 8; ++e) { const float t = Tau * static_cast<float>(e) / 8, o = graded(x + std::cos(t) * std::max(12.0f, l.flat * 0.8f), y + std::sin(t) * std::max(12.0f, l.flat * 0.8f)); uneven += std::fabs(o - z) / 8; about8 += graded(x + std::cos(t) * 120, y + std::sin(t) * 120) / 8; }
			auto short_ = [](float have, float want) { return std::max(0.0f, want - have); };
			float good = -r * 0.05f - short_(road, l.flat + 14) * 1.5f - short_(town, l.flat + 20) * 3;
			if (sea_) { good -= std::fabs(z - (sea - 7)) + (z > sea - 2 ? 100 : 0); }
			else
			{
				good += std::clamp(z - about8, -15.0f, 25.0f) * 0.6f - uneven * 1.2f - (z < sea + 3 ? 200 : 0);
				good -= m.kind == K::Falls ? std::fabs(water - 26) * 0.8f : short_(water, l.flat + 14) * 1.5f;
			}
			if (good > best) { best = good; l.x = x; l.y = y; l.z = z - uneven * 0.25f; }
		}
		if (best < -1e8f) { l.x = about.x; l.y = about.y; l.z = graded(l.x, l.y); }
		if (wet)
		{
			// Across the river, or beside it and facing it.
			const Near river = nearest(riverIndex_, l.x, l.y);
			float least = 1e9f;
			for (int k = 0; k < 48; ++k) { const float a = Tau * static_cast<float>(k) / 48, d = nearest(riverIndex_, l.x + std::cos(a) * (m.kind == K::Span ? 25.0f : 12.0f), l.y + std::sin(a) * (m.kind == K::Span ? 25.0f : 12.0f)).d * (m.kind == K::Span ? -1.0f : 1.0f); if (d < least) { least = d; l.turn = a; } }
			if (river.d < 200) { l.z = river.z + (m.kind == K::Span ? 0.5f : 0.4f); }
		}
		l.z = sea_ ? sea : std::max(l.z, sea + 3);
		if (m.kind == K::SkyStone) { l.z = std::max(l.z - 5, sea + 4); if ((m.look >> 1) % 2 == 0) { l.pool = 40; } }
		found.push_back(l);
	}
	landmarks = std::move(found);
	sights_.assign(idx(map_.n * map_.n), {});
	for (size_t i = 0; i < landmarks.size(); ++i)
	{
		const float wide = landmarks[i].flat + 100;
		if (landmarks[i].flat <= 0) { continue; }
		auto cell = [&](float v, float from) { return std::clamp(static_cast<int>(std::floor((v - from) / scale_)), 0, map_.n - 1); };
		for (int cy = cell(landmarks[i].y - wide, top); cy <= cell(landmarks[i].y + wide, top); ++cy) { for (int cx = cell(landmarks[i].x - wide, left); cx <= cell(landmarks[i].x + wide, left); ++cx) { sights_[idx(cy * map_.n + cx)].push_back(static_cast<int>(i)); } }
	}
}

// With the ground made ready under each landmark.
float Country::height(float x, float y) const
{
	float z = graded(x, y);
	const int cx = static_cast<int>(std::floor((x - left) / scale_)), cy = static_cast<int>(std::floor((y - top) / scale_));
	if (sights_.empty() || cx < 0 || cy < 0 || cx >= map_.n || cy >= map_.n) { return z; }
	for (int i : sights_[idx(cy * map_.n + cx)])
	{
		const Landmark& l = landmarks[idx(i)];
		const float d = std::hypot(x - l.x, y - l.y);
		if (d > l.flat + 50) { continue; }
		// Roads, rivers and houses were there first.
		const float leave = std::min({ease(1, 14, toRoad(x, y)), ease(2, 14, toWater(x, y)), ease(3, 20, toSettlement(x, y))});
		float to = l.z;
		switch (static_cast<LandmarkKind>(l.kind))
		{
		case LandmarkKind::Table:
		{
			const float edge = d + rough(seed_ + 71, x / 26, y / 26, 3) * 16;
			to = l.z + 34 * (0.35f * ease(l.flat + 12, l.flat - 2, edge) + 0.65f * ease(l.flat, l.flat - 7, edge)) + rough(seed_ + 72, x / 20, y / 20, 2) * 1.2f;
			break;
		}
		case LandmarkKind::SkyStone: to = l.z + 7 * ease(24, 44, d) + 3.5f * ease(30, 44, d) * ease(58, 46, d) - (l.pool > 0 ? 2.6f * ease(40, 26, d) : 0); break;
		default: break;
		}
		z = mix(z, to, leave * ease(l.flat + 46, l.flat, d));
	}
	return z;
}

float Country::graded(float x, float y) const
{
	const Near river = nearest(riverIndex_, x, y), road = nearest(roadIndex_, x, y);
	float z = banked(x, y, river);
	const float verge = road.d - road.half;
	const float slope = std::clamp(std::fabs(road.z - z) * 1.7f, 16.0f, Reach - 5);  // a deep cutting is a wide one
	if (verge < slope) { z = mix(road.z, z, ease(0.8f, slope, verge)); }
	const float out = river.d - river.half;
	if (out < 1.5f) { z = mix(river.z - 1.4f, z, ease(-2.5f, 1.5f, out)); }
	for (const Settlement& t : settlements)
	{
		// The settlement lays its own ground, so stay out of sight beneath it.
		const float in = std::min({x - t.x, y - t.y, t.x + t.w - x, t.y + t.h - y});
		if (in > 0) { z = std::min(z, mix(t.level - Street - 0.03f, t.level - 1.8f, ease(4, 14, in))); }
	}
	return z;
}

Land Country::land(float x, float y) const
{
	// Bend the borders, or the map's square cells would show.
	const float wx = x + rough(seed_ + 21, x / 70, y / 70, 3) * scale_ * 1.1f, wy = y + rough(seed_ + 22, x / 70, y / 70, 3) * scale_ * 1.1f;
	const int cx = static_cast<int>(std::floor((wx - left) / scale_)), cy = static_cast<int>(std::floor((wy - top) / scale_));
	Land l = map_.at(cx, cy);
	if (l == Land::River) { for (int k = 1; k < 4 && l == Land::River; ++k) { l = map_.at(cx + k, cy); } if (l == Land::River || l == Land::Sea) { l = Land::Meadow; } }
	return l;
}

float Country::waterAt(float x, float y) const
{
	if (toSettlement(x, y) < 0) { return -10000; }  // the settlement draws its own
	const Near r = nearest(riverIndex_, x, y);
	if (r.d < r.half + 1) { return r.z; }
	const int cx = static_cast<int>(std::floor((x - left) / scale_)), cy = static_cast<int>(std::floor((y - top) / scale_));
	if (cx >= 0 && cy >= 0 && cx < map_.n && cy < map_.n) { for (int i : sights_[idx(cy * map_.n + cx)]) { const Landmark& l = landmarks[idx(i)]; if (l.pool > 0 && std::hypot(x - l.x, y - l.y) < l.pool) { return poolLevel(l); } } }
	return height(x, y) < sea ? sea : -10000;
}

float Country::toRoad(float x, float y) const { const Near r = nearest(roadIndex_, x, y); return r.d - r.half; }
float Country::toWater(float x, float y) const { const Near r = nearest(riverIndex_, x, y); return r.d - r.half; }
float Country::toSettlement(float x, float y) const
{
	float d = 1e9f;
	for (const Settlement& t : settlements) { d = std::min(d, std::max({t.x - x, y - t.y - t.h, x - t.x - t.w, t.y - y})); }
	return d;
}

float Country::trees(float x, float y) const
{
	if (toSettlement(x, y) < 25 || toRoad(x, y) < 4 || toWater(x, y) < 2) { return 0; }
	const float clump = rough(seed_ + 31, x / 45, y / 45, 3);
	const int cx = static_cast<int>(std::floor((x - left) / scale_)), cy = static_cast<int>(std::floor((y - top) / scale_));
	float open = 1;
	if (cx >= 0 && cy >= 0 && cx < map_.n && cy < map_.n && !sights_.empty())
	{
		for (int i : sights_[idx(cy * map_.n + cx)])
		{
			const Landmark& l = landmarks[idx(i)];
			const LandmarkKind k = static_cast<LandmarkKind>(l.kind);
			const float d = std::hypot(x - l.x, y - l.y);
			if (d < l.flat + 4 && k != LandmarkKind::Table) { return 0; }
			// The tall ones stand in the open, so that walkers see all of them.
			if (k == LandmarkKind::Colossus || k == LandmarkKind::Elder || k == LandmarkKind::Beacon || k == LandmarkKind::Watch || k == LandmarkKind::Horn || l.kind > static_cast<int>(LandmarkKind::Harp)) { open = std::min(open, 0.04f + ease(l.flat + 25, l.flat + 95, d)); }
		}
	}
	float chance = 0;
	switch (land(x, y))
	{
	case Land::Forest: chance = 0.75f + clump * 0.5f; break;
	case Land::Hill: chance = 0.12f + clump * 0.5f; break;
	case Land::Plain: chance = clump * 0.35f - 0.03f; break;
	case Land::Meadow: chance = clump * 0.25f - 0.05f; break;
	case Land::Mountain: chance = 0.03f + clump * 0.2f; break;
	default: return 0;
	}
	return std::clamp(chance, 0.0f, 0.95f) * std::min(1.0f, open);
}

int Country::treeKind(float x, float y, float z, float luck) const
{
	enum { Oak, Birch, Pine, Fir, Snag };
	if (luck < 0.012f) { return Snag; }
	const float high = ease(60, 260, z - sea), group = rough(seed_ + 32, x / 210, y / 210, 2);  // each kind keeps to its own woods
	if (luck < 0.1f + 0.9f * high) { return Fir; }
	if (z - sea < 14 || group > 0.16f) { return Pine; }
	return group < -0.1f || luck > 0.92f ? Birch : Oak;
}

Country::Colour Country::leaves(int kind, float x, float y, float luck, float autumn) const
{
	// The Vale is known by its emberleaf: here and there a copper tree all year, and every old wood red in autumn.
	const Colour green[5] = {{0.1f, 0.19f, 0.035f}, {0.2f, 0.24f, 0.05f}, {0.055f, 0.13f, 0.05f}, {0.035f, 0.095f, 0.045f}, {0.1f, 0.1f, 0.05f}};
	const Colour copper[5] = {{0.36f, 0.15f, 0.03f}, {0.42f, 0.26f, 0.035f}, {0.1f, 0.14f, 0.045f}, {0.045f, 0.1f, 0.05f}, {0.1f, 0.1f, 0.05f}};
	const Colour red[5] = {{0.44f, 0.07f, 0.018f}, {0.52f, 0.22f, 0.025f}, {0.12f, 0.13f, 0.04f}, {0.05f, 0.1f, 0.045f}, {0.1f, 0.1f, 0.05f}};
	kind = std::clamp(kind, 0, 4);
	const float patch = rough(seed_ + 33, x / 130, y / 130, 3) + (luck - 0.5f) * 0.5f, hint = ease(0.2f, 0.42f, patch) * 0.9f;
	// Not every tree turns on the same day.
	const float turned = ease(0, 0.45f, autumn * 1.45f - 0.5f + patch * 0.5f + 0.25f * luck), light = 0.8f + 0.4f * luck;
	const Colour &a = green[kind], &b = copper[kind], &c = red[kind];
	auto one = [&](float g, float h, float r) { return mix(mix(g, h, std::max(hint, std::min(1.0f, turned * 2) * 0.8f)), r, turned * (0.65f + 0.35f * luck)) * light; };
	return {one(a.r, b.r, c.r), one(a.g, b.g, c.g), one(a.b, b.b, c.b), 0};
}

float Country::glow(float x, float y) const
{
	if (land(x, y) != Land::Meadow || toRoad(x, y) < 1.5f || toWater(x, y) < 2 || toSettlement(x, y) < 8) { return 0; }
	return ease(0.04f, 0.2f, rough(seed_ + 51, x / 110, y / 110, 3));
}

Country::Colour Country::colour(float x, float y, float z, float steepness) const
{
	auto blend = [](Colour a, Colour b, float t) { return Colour{mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t), mix(a.white, b.white, t)}; };
	const Colour grass{0.1f, 0.165f, 0.058f}, meadow{0.155f, 0.195f, 0.065f}, wood{0.066f, 0.1f, 0.042f}, heath{0.17f, 0.145f, 0.06f}, gold{0.27f, 0.215f, 0.06f}, deep{0.06f, 0.12f, 0.052f}, sand{0.42f, 0.34f, 0.2f}, mud{0.13f, 0.1f, 0.06f}, dirt{0.24f, 0.165f, 0.095f};
	// Rock is warm in one part of the country and blue-grey in another, and its layers show.
	const float bands = rough(seed_ + 44, (z + rough(seed_ + 45, x / 60, y / 60, 2) * 8) / 4.5f, 0.5f, 2);
	Colour rock = blend(Colour{0.185f, 0.19f, 0.205f}, Colour{0.33f, 0.235f, 0.16f}, ease(-0.15f, 0.2f, rough(seed_ + 46, x / 1500, y / 1500, 2)));
	rock = blend(rock, Colour{rock.r * 0.6f, rock.g * 0.6f, rock.b * 0.66f}, ease(0.0f, 0.25f, bands));
	Colour c = grass;
	switch (land(x, y))
	{
	case Land::Meadow: c = meadow; break;
	case Land::Forest: c = wood; break;
	case Land::Hill: c = heath; break;
	case Land::Mountain: c = blend(heath, rock, 0.5f); break;
	default: break;
	}
	c = blend(grass, c, ease(0, 60, toSettlement(x, y)));
	// Broad strokes of gold and deep green, and smaller ones within them.
	const float stroke = rough(seed_ + 41, x / 95, y / 95, 4), dab = rough(seed_ + 42, x / 17, y / 17, 2);
	c = blend(c, gold, ease(0.08f, 0.4f, stroke + dab * 0.35f) * 0.75f);
	c = blend(c, deep, ease(0.08f, 0.4f, -stroke + dab * 0.35f) * 0.7f);
	const int cx = static_cast<int>(std::floor((x - left) / scale_)), cy = static_cast<int>(std::floor((y - top) / scale_));
	if (cx >= 0 && cy >= 0 && cx < map_.n && cy < map_.n && !sights_.empty())
	{
		for (int i : sights_[idx(cy * map_.n + cx)])
		{
			// Table hills come with a red cliff, or a striped one.
			const Landmark& l = landmarks[idx(i)];
			if (l.kind != static_cast<int>(LandmarkKind::Table) || std::hypot(x - l.x, y - l.y) > l.flat + 20) { continue; }
			rock = (l.look >> 1) % 2 && std::sin((z - l.z) * 1.1f) > 0 ? Colour{0.55f, 0.47f, 0.38f} : Colour{0.36f, 0.14f, 0.08f};
		}
	}
	c = blend(c, rock, ease(0.16f, 0.3f, steepness + dab * 0.08f));
	const float above = z + base_;
	c.white = ease(1.12f, 1.4f, above / (255 * rise_) + rough(seed_ + 43, x / 80, y / 80, 3) * 0.14f) * (1 - ease(0.25f, 0.42f, steepness));
	c = blend(sand, c, ease(1.0f, 2.8f, z - sea));
	c = blend(mud, c, ease(0, 2.5f, toWater(x, y)));
	c = blend(dirt, c, ease(-0.4f, 1.2f, toRoad(x, y)));
	return c;
}
}  // namespace hz
