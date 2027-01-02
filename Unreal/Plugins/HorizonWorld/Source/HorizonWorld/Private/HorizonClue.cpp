#include "HorizonClue.h"

#include <cmath>

#include "HorizonClay.h"
#include "horizon/justice.h"

namespace hz::clue
{
namespace
{
using namespace clay;
constexpr V3 Up{0, 0, 1}, Mud{0.045f, 0.03f, 0.02f}, Iron{0.05f, 0.05f, 0.055f};
constexpr float Lies = 0.012f;  // just clear of the boards
float f(int v) { return static_cast<float>(v); }
float away(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

/** A flat mark on the floor with a ragged edge, turned by some angle. */
void stain(Mesh& m, Dice& d, V3 at, float longer, float wider, V3 colour, float turn = 0, float ragged = 0.12f)
{
	constexpr int Round = 14;
	const V3 x = round(turn, 1), y = round(turn + Tau / 4, 1);
	const int32_t mid = put(m, at, Up, colour);
	for (int k = 0; k < Round; ++k) { const float a = Tau * f(k) / Round, r = 1 + d(-ragged, ragged); put(m, at + x * (std::cos(a) * longer * r) + y * (std::sin(a) * wider * r), Up, colour * d(0.8f, 1.2f)); }
	for (int k = 0; k < Round; ++k) { face(m, mid, mid + 1 + k, mid + 1 + (k + 1) % Round); }
}
void crumbs(Mesh& m, Dice& d, int count, float spread, float size, V3 colour)
{
	for (int k = 0; k < count; ++k)
	{
		const float far = spread * std::sqrt(d()), s = size * d(0.5f, 1.3f);
		const V3 at = round(d(0, Tau), far, Lies);
		block(m, d, at + V3{0, 0, s * 0.4f}, {s, s * d(0.5f, 0.9f), s * 0.5f}, d(0, Tau), colour * d(0.75f, 1.25f), 0.2f, Up, 0);
	}
}
/** A strand that lies in a curve. */
void strand(Mesh& m, Dice& d, V3 from, V3 way, float length, float thick, V3 colour, V3 bends)
{
	constexpr int Steps = 7;
	V3 at = from, go = unit(way);
	for (int k = 0; k < Steps; ++k) { const V3 next = at + go * (length / Steps); limb(m, at, next, thick, thick * 0.9f, 4, colour); go = unit(go + bends * (1.0f / Steps) + any(d) * 0.05f); at = next; }
}
void sole(Mesh& m, Dice& d, V3 at, float longer, float turn, bool left)
{
	const V3 x = round(turn, 1), y = round(turn + Tau / 4, 1) * (left ? 1.0f : -1.0f);
	stain(m, d, at + x * (longer * 0.17f) + y * (longer * 0.02f), longer * 0.3f, longer * 0.19f, Mud, turn, 0.07f);
	stain(m, d, at - x * (longer * 0.33f), longer * 0.16f, longer * 0.14f, Mud, turn, 0.07f);
}
void sheet(Mesh& m, V3 mid, float w, float h, float turn, V3 colour, float lift = 0)
{
	const V3 x = round(turn, w / 2), y = round(turn + Tau / 4, h / 2), up{0, 0, lift};
	quad(m, mid - x - y, mid - y + up, mid + y + up * 0.6f, mid - x + y, unit(Up + x * (-lift * 4)), colour);
	quad(m, mid - y + up, mid + x - y, mid + x + y, mid + y + up * 0.6f, unit(Up + x * (lift * 4)), colour * 0.85f);
}
}

std::vector<Spot> spots(const Place& place, const Case& about, float street)
{
	std::vector<Spot> all;
	Dice d(static_cast<uint32_t>(about.id) * 7919u + static_cast<uint32_t>(place.id) * 31u + 11u);
	const V3 out = place.facing == 0 ? V3{0, 1, 0} : place.facing == 1 ? V3{-1, 0, 0} : place.facing == 2 ? V3{0, -1, 0} : V3{1, 0, 0}, along{out.y, out.x, 0};
	const float in = std::atan2(-out.y, -out.x), from = std::atan2(out.y, out.x);
	const Door* door = nullptr;
	for (const Door& q : place.doors) { if (q.b == None && q.floor == 0 && !door) { door = &q; } }
	const bool inside = door && !place.outdoor && door->a >= 0 && door->a < static_cast<int>(place.rooms.size());
	const V3 step = inside ? V3{door->x, door->y, 0} : V3{(static_cast<float>(place.doorX) + 0.5f) * kTile, (static_cast<float>(place.doorY) + 0.5f) * kTile, street};
	std::vector<V3> taken;
	auto clear = [&](V3 p, float room)
	{
		for (const V3& q : taken) { if (away(p, q) < 0.75f) { return false; } }
		if (!inside) { return true; }
		const Room& r = place.rooms[static_cast<size_t>(door->a)];
		if (p.x < r.x + 0.4f || p.y < r.y + 0.4f || p.x > r.x + r.w - 0.4f || p.y > r.y + r.h - 0.4f) { return false; }
		for (const Furn& q : place.furniture) { if (q.room == door->a && p.x > q.x - room && p.x < q.x + q.w + room && p.y > q.y - room && p.y < q.y + q.h + room) { return false; } }
		for (const Stair& q : place.stairs) { if (std::fabs(p.x - q.x) < 0.75f && std::fabs(p.y - q.y) < 1.1f) { return false; } }
		return true;
	};
	for (const Clue& c : about.clues)
	{
		const bool post = c.kind == ClueKind::Hair || (c.kind == ClueKind::Habit && c.value == 2);
		if (post && inside) { all.push_back({step + along * (c.kind == ClueKind::Hair ? 0.66f : -0.66f) + out * 0.245f + V3{0, 0, 1.05f}, from}); continue; }
		const bool tread = c.kind == ClueKind::Tread || (c.kind == ClueKind::Habit && c.value == 7);
		V3 best = step - out * 0.8f;
		for (int k = 0; k < 160; ++k)
		{
			// Footprints are where somebody came in. The rest is further off, but never out of sight of the door.
			const float deep = tread ? d(0.5f, 1.1f) : d(0.9f, 1.6f + 0.02f * f(k)), aside = tread ? d(-0.35f, 0.35f) : d(-1.2f - 0.015f * f(k), 1.2f + 0.015f * f(k));
			const V3 p = step - out * deep + along * aside;
			if (clear(p, k < 100 ? 0.3f : 0.12f)) { best = p; break; }
		}
		taken.push_back(best);
		all.push_back({best, tread ? in + d(-0.3f, 0.3f) : d(0, Tau)});
	}
	return all;
}

figure::Mesh shape(const Clue& c)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(c.kind) * 97u + c.value * 13u + 3u);
	if (c.kind == ClueKind::Hair)
	{
		// The staple that the latch drops into, and what is wound round it.
		static const V3 hairs[] = {{0.06f, 0.032f, 0.018f}, {0.12f, 0.06f, 0.028f}, {0.26f, 0.15f, 0.065f}, {0.55f, 0.39f, 0.15f}, {0.42f, 0.1f, 0.025f}, {0.015f, 0.014f, 0.015f}, {0.45f, 0.45f, 0.46f}};
		const V3 colour = hairs[std::min<int>(c.value, 6)];
		block(m, d, {0.008f, 0, 0}, {0.008f, 0.03f, 0.07f}, 0, Iron, 0.05f, Up, 0);
		limb(m, {0.01f, 0, 0.035f}, {0.05f, 0, 0.03f}, 0.008f, 0.008f, 5, Iron); limb(m, {0.05f, 0, 0.032f}, {0.05f, 0, -0.03f}, 0.008f, 0.007f, 5, Iron);
		strand(m, d, {0.045f, -0.02f, 0.012f}, {0.3f, 1, 0.35f}, 0.16f, 0.0022f, colour, {0.1f, -0.2f, -1.8f});
		strand(m, d, {0.045f, 0.02f, 0.01f}, {0.4f, -1, 0.1f}, 0.24f, 0.0022f, colour, {0, 0.5f, -2.2f});
		return m;
	}
	if (c.kind == ClueKind::Tread)
	{
		constexpr float Long[] = {0.2f, 0.27f, 0.34f, 0.3f};
		const float longer = Long[std::min<int>(c.value, 3)];
		for (int k = 0; k < 2; ++k)
		{
			const V3 at{-0.18f + 0.42f * f(k), k ? 0.1f : -0.1f, Lies};
			if (c.value < 3) { sole(m, d, at, longer, k ? 0.1f : -0.1f, k == 1); continue; }
			stain(m, d, at, 0.1f, 0.085f, Mud);
			for (int t = -1; t <= 1; ++t) { const V3 way = round(f(t) * 0.45f, 1); stain(m, d, at + way * 0.15f, 0.06f, 0.022f, Mud, f(t) * 0.45f); limb(m, at + way * 0.2f, at + way * 0.27f, 0.008f, 0.001f, 4, Mud * 0.5f); }
		}
		crumbs(m, d, 5, 0.3f, 0.008f, Mud * 1.5f);
		return m;
	}
	if (c.kind == ClueKind::Habit)
	{
		switch (c.value)
		{
		case 0: stain(m, d, {0, 0, Lies}, 0.06f, 0.05f, {0.2f, 0.2f, 0.2f}, 0, 0.3f); blob(m, d, {0, 0, 0.016f}, {0.024f, 0.024f, 0.016f}, 5, 9, {0.5f, 0.49f, 0.47f}); crumbs(m, d, 12, 0.06f, 0.005f, {0.42f, 0.41f, 0.4f}); break;
		case 1: limb(m, {-0.02f, 0, 0.02f}, {0.02f, 0.005f, 0.018f}, 0.006f, 0.008f, 6, {0.13f, 0.05f, 0.02f}, {0, 0.004f, 0}); blob(m, d, {0.027f, 0.005f, 0.019f}, {0.012f, 0.011f, 0.011f}, 4, 7, {0.2f, 0.08f, 0.03f}); crumbs(m, d, 5, 0.04f, 0.004f, {0.15f, 0.06f, 0.03f}); stain(m, d, {0, 0, Lies}, 0.04f, 0.03f, {0.06f, 0.04f, 0.025f}); break;
		case 2:  // a bolt hanging by one nail, and the gouges beside it
			block(m, d, {0.014f, 0.01f, 0}, {0.012f, 0.02f, 0.085f}, 0, Iron * 1.6f, 0.04f, {0, 0.45f, 1}, 0);
			limb(m, {0.02f, 0.05f, 0.09f}, {0.045f, 0.055f, 0.085f}, 0.005f, 0.007f, 5, Iron * 2);
			for (int k = 0; k < 4; ++k) { const float z = -0.1f + 0.045f * f(k); limb(m, {0.001f, -0.1f, z}, {0.001f, -0.03f, z + 0.05f}, 0.005f, 0.002f, 4, {0.6f, 0.52f, 0.4f}); }
			break;
		case 3: for (int k = 0; k < 3; ++k) { for (int n = 0; n < 5; ++n) { const V3 at{-0.16f + 0.15f * f(k) + 0.008f * f(n % 2), -0.06f + 0.03f * f(n), 0.003f}; limb(m, at, at + V3{0.1f, 0.012f, 0}, 0.0045f, 0.002f, 4, {0.52f, 0.4f, 0.25f}); } } break;
		case 4:
		{
			constexpr V3 Blue{0.05f, 0.14f, 0.5f};
			for (int k = 0; k < 12; ++k) { const float a = Tau * f(k) / 12, b = Tau * f(k + 1) / 12; limb(m, {std::cos(a) * 0.022f, std::sin(a) * 0.015f, 0.016f}, {std::cos(b) * 0.022f, std::sin(b) * 0.015f, 0.016f}, 0.003f, 0.003f, 4, Blue); }
			blob(m, d, {0.022f, 0, 0.018f}, {0.008f, 0.008f, 0.007f}, 4, 6, Blue * 1.2f);
			strand(m, d, {0.025f, 0, 0.016f}, {1, 0.5f, 0}, 0.07f, 0.003f, Blue, {0, -1.4f, 0}); strand(m, d, {0.025f, 0, 0.016f}, {1, -0.7f, 0}, 0.05f, 0.003f, Blue, {0, 1.8f, 0});
			break;
		}
		case 5: for (int k = 0; k < 9; ++k) { const V3 at = round(d(0, Tau), 0.1f * std::sqrt(d()), 0.02f); blob(m, d, at, {0.016f, 0.013f, 0.01f}, 4, 7, V3{0.26f, 0.14f, 0.06f} * d(0.8f, 1.3f)); stain(m, d, at + V3{0, 0, 0.0095f}, 0.008f, 0.007f, {0.07f, 0.04f, 0.02f}); } crumbs(m, d, 10, 0.12f, 0.005f, {0.3f, 0.18f, 0.09f}); break;
		case 7: sole(m, d, {0, -0.1f, Lies}, 0.27f, 0, false); stain(m, d, {-0.05f, 0.12f, Lies}, 0.3f, 0.045f, Mud, -0.06f, 0.2f); stain(m, d, {0.2f, 0.1f, Lies + 0.002f}, 0.1f, 0.06f, Mud * 0.8f, -0.06f); break;
		default: break;  // soap leaves nothing to see
		}
		return m;
	}
	constexpr V3 Flour{0.75f, 0.72f, 0.64f}, Wood{0.5f, 0.33f, 0.16f}, Soot{0.015f, 0.014f, 0.014f};
	auto thumb = [&](V3 colour) { stain(m, d, {0, 0, Lies + 0.002f}, 0.022f, 0.016f, colour, 0, 0.05f); for (int k = 0; k < 3; ++k) { stain(m, d, {0.01f - 0.008f * f(k), 0.035f + 0.024f * f(k), Lies + 0.002f}, 0.016f, 0.01f, colour * 0.9f, 0.2f, 0.06f); } };
	switch (c.value)
	{
	case 0: for (int k = 0; k < 14; ++k) { const V3 at = round(d(0, Tau), 0.11f * d(), 0.015f); limb(m, at, at + round(d(0, Tau), d(0.03f, 0.06f), 0.004f), 0.002f, 0.002f, 4, V3{0.55f, 0.42f, 0.16f} * d(0.8f, 1.2f)); } crumbs(m, d, 8, 0.1f, 0.012f, Mud * 2); break;
	case 1: for (int k = 0; k < 5; ++k) { blob(m, d, round(Tau * f(k) / 5, 0.022f, 0.026f), {0.026f, 0.022f, 0.018f}, 5, 8, {0.62f, 0.58f, 0.49f}, 0.3f); } break;
	case 2: stain(m, d, {0, 0, Lies}, 0.1f, 0.07f, Flour * 0.5f, 0.4f, 0.35f); thumb(Flour); break;
	case 3: stain(m, d, {0, 0, Lies}, 0.13f, 0.05f, Flour * 0.7f, 0.5f, 0.35f); blob(m, d, {0.04f, 0.02f, 0.018f}, {0.03f, 0.018f, 0.01f}, 5, 8, {0.7f, 0.6f, 0.42f}); break;
	case 4: thumb({0.62f, 0.56f, 0.42f}); stain(m, d, {-0.05f, -0.03f, Lies}, 0.04f, 0.02f, {0.5f, 0.44f, 0.32f}, 0.7f, 0.3f); break;
	case 5: for (int k = 0; k < 16; ++k) { const float a = d(0, Tau); stain(m, d, round(d(0, Tau), 0.09f * std::sqrt(d()), Lies + 0.001f * f(k % 5)), 0.011f, 0.009f, V3{0.5f, 0.58f, 0.62f} * d(0.7f, 1.3f), a, 0.04f); } break;
	case 6: for (int k = 0; k < 20; ++k) { const float a = Tau * f(k) / 20, b = Tau * f(k + 1) / 20; quad(m, round(a, 0.042f, Lies), round(b, 0.042f, Lies), round(b, 0.05f, Lies), round(a, 0.05f, Lies), Up, V3{0.14f, 0.07f, 0.02f} * d(0.7f, 1.2f)); } break;
	case 7: stain(m, d, {0, 0, Lies}, 0.1f, 0.08f, Wood * 0.9f, 0, 0.35f); for (int k = 0; k < 5; ++k) { block(m, d, round(d(0, Tau), 0.08f * d(), 0.022f), {0.028f, 0.012f, 0.005f}, d(0, Tau), {0.09f, 0.055f, 0.035f}, 0.2f, unit(Up + any(d) * 0.3f), 0); } break;
	case 8: stain(m, d, {0, 0, Lies}, 0.09f, 0.06f, Soot, 0.3f, 0.35f); for (int k = 0; k < 14; ++k) { const float a = 0.6f * f(k), r = 0.012f + 0.0008f * f(k); limb(m, V3{0.03f + 0.003f * f(k), std::cos(a) * r, 0.03f + std::sin(a) * r}, V3{0.033f + 0.003f * f(k), std::cos(a + 0.6f) * r, 0.03f + std::sin(a + 0.6f) * r}, 0.003f, 0.003f, 4, {0.2f, 0.21f, 0.24f}); } break;
	case 9: stain(m, d, {0, 0, Lies}, 0.12f, 0.08f, {0.34f, 0.34f, 0.35f}, 0.3f, 0.35f); crumbs(m, d, 9, 0.1f, 0.007f, {0.3f, 0.3f, 0.31f}); break;
	case 10: for (int k = 0; k < 4; ++k) { strand(m, d, round(d(0, Tau), 0.03f, 0.014f), round(d(0, Tau), 1), d(0.08f, 0.14f), 0.0026f, {0.6f, 0.54f, 0.42f}, round(d(0, Tau), 2.0f)); } break;
	case 11: limb(m, {-0.025f, 0, 0.016f}, {0.005f, 0, 0.016f}, 0.0022f, 0.0022f, 5, {0.6f, 0.6f, 0.62f}); limb(m, {0.005f, 0, 0.016f}, {0.024f, 0.018f, 0.018f}, 0.0022f, 0.0008f, 5, {0.6f, 0.6f, 0.62f}); blob(m, d, {-0.027f, 0, 0.018f}, {0.006f, 0.006f, 0.006f}, 4, 7, {0.7f, 0.65f, 0.5f}, 0.02f); break;
	case 12: for (int k = 0; k < 18; ++k) { const float a = 0.5f * f(k), b = a + 0.5f, r = 0.014f + 0.0006f * f(k), x = 0.0035f * f(k) - 0.03f; for (const float in : {1.0f, -1.0f}) { quad(m, {x, std::cos(a) * r, 0.034f + std::sin(a) * r}, {x + 0.0035f, std::cos(b) * r, 0.034f + std::sin(b) * r}, {x + 0.0155f, std::cos(b) * r, 0.034f + std::sin(b) * r}, {x + 0.012f, std::cos(a) * r, 0.034f + std::sin(a) * r}, {0, std::cos(a) * in, std::sin(a) * in}, V3{0.66f, 0.47f, 0.24f} * d(0.85f, 1.15f)); } } break;
	case 13: for (int k = 0; k < 5; ++k) { const float a = -0.9f + 0.45f * f(k); leaf(m, {0, 0, 0.014f}, round(a, 1, 0.1f), Up, 0.045f, 0.02f, {0.24f, 0.27f, 0.1f}); } limb(m, {-0.04f, 0, 0.014f}, {0, 0, 0.014f}, 0.002f, 0.002f, 4, {0.2f, 0.14f, 0.06f}); break;
	case 14: sheet(m, {0, 0, Lies}, 0.07f, 0.055f, 0.4f, {0.34f, 0.22f, 0.11f}, 0.012f); break;
	case 15: crumbs(m, d, 3, 0.04f, 0.016f, {0.58f, 0.55f, 0.48f}); crumbs(m, d, 10, 0.08f, 0.005f, {0.6f, 0.57f, 0.5f}); break;
	case 16: for (int k = 0; k < 3; ++k) { blob(m, d, {0.035f * f(k), 0.012f * f(k % 2), 0.013f}, {0.016f - 0.004f * f(k), 0.015f - 0.004f * f(k), 0.006f}, 4, 9, {0.78f, 0.7f, 0.5f}, 0.05f); } break;
	case 17: stain(m, d, {0, 0, Lies}, 0.035f, 0.03f, {0.06f, 0.045f, 0.015f}, 0, 0.1f); stain(m, d, {0.055f, 0.02f, Lies}, 0.01f, 0.009f, {0.06f, 0.045f, 0.015f}); break;
	case 18: stain(m, d, {0, 0, Lies}, 0.022f, 0.02f, {0.008f, 0.01f, 0.03f}, 0, 0.3f); for (int k = 0; k < 5; ++k) { stain(m, d, round(d(0, Tau), d(0.03f, 0.05f), Lies), 0.004f, 0.003f, {0.008f, 0.01f, 0.03f}); } break;
	default: for (int k = 0; k < 4; ++k) { stain(m, d, {k == 3 ? 0.0f : 0.02f, -0.03f + 0.022f * f(k), Lies}, 0.018f, 0.008f, {0.72f, 0.72f, 0.7f}, 0, 0.1f); } break;
	}
	return m;
}

const char* ask(const Clue& c)
{
	if (c.kind == ClueKind::Hair) { return "look at what is caught on the latch"; }
	if (c.kind == ClueKind::Tread || (c.kind == ClueKind::Habit && c.value == 7)) { return "look at the footprint"; }
	if (c.kind == ClueKind::Habit && c.value == 2) { return "look at the bolt"; }
	if (c.kind == ClueKind::Habit && c.value == 3) { return "look at the scratches"; }
	if (c.kind == ClueKind::Habit && c.value == 6) { return "breathe in"; }
	return "look closer";
}
}  // namespace hz::clue
