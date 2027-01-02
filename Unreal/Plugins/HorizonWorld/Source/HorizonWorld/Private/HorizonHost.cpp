#include "HorizonHost.h"

#include "HorizonClay.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace hz::host
{
namespace
{
using namespace clay;
using figure::Body;
using figure::Joint;
using figure::Pose;
constexpr float Street = -0.15f;
const V3 oak{0.1f, 0.062f, 0.036f}, pale{0.24f, 0.16f, 0.09f}, steel{0.2f, 0.2f, 0.21f}, canvas{0.5f, 0.45f, 0.35f}, white{1, 1, 1}, earth{0.1f, 0.075f, 0.045f};
float f(int v) { return static_cast<float>(v); }
float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float wave(float t) { return std::sin(t * Tau); }
float luck(uint32_t a, int b, int c = 0) { Dice d(a * 31u + static_cast<uint32_t>(b) * 7919u + static_cast<uint32_t>(c) * 104729u); return d(); }
/** In centimetres, without moss. */
void plank(Mesh& m, Dice& d, V3 middle, V3 half, V3 colour, float turn = 0, V3 lean = {0, 0, 1}) { block(m, d, middle, half, turn, colour, 0.03f, lean, 0); }
void wheel(Mesh& m, Dice& d, V3 mid, float size, V3 colour)
{
	constexpr int Round = 12;
	for (int k = 0; k < Round; ++k)
	{
		const float a = Tau * f(k) / Round, b = Tau * f(k + 1) / Round;
		limb(m, mid + V3{std::cos(a) * size, 0, std::sin(a) * size}, mid + V3{std::cos(b) * size, 0, std::sin(b) * size}, size * 0.11f, size * 0.11f, 4, colour);
		if (k % 2 == 0) { limb(m, mid, mid + V3{std::cos(a) * size, 0, std::sin(a) * size}, size * 0.05f, size * 0.05f, 4, colour * 1.3f); }
	}
	blob(m, d, mid, {size * 0.17f, size * 0.2f, size * 0.17f}, 4, 6, colour * 0.8f, 0.02f);
}
}  // namespace

Mesh kit(Kit which)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(which) + 11);
	switch (which)
	{
	case Kit::Helm:  // a kettle hat, in the head's own measure
	{
		constexpr int Round = 14;
		const float rings[][3] = {{17.5f, 20.5f, 0.75f}, {17.2f, 21.5f, 1.0f}, {10.6f, 24, 1.1f}, {9.8f, 28, 1.05f}, {7, 32, 1.15f}, {2.5f, 34.5f, 1.3f}};
		for (size_t r = 0; r + 1 < std::size(rings); ++r)
		{
			for (int k = 0; k < Round; ++k)
			{
				const float a = Tau * f(k) / Round, b = Tau * f(k + 1) / Round;
				auto at = [&](size_t q, float t) { return V3{std::cos(t) * rings[q][0] - 0.5f, std::sin(t) * rings[q][0] * 0.94f, rings[q][1]}; };
				const V3 out = unit(round(a + Tau / Round / 2, r == 0 ? 1.0f : 0.5f, r == 0 ? -0.4f : 0.9f));
				quad(m, at(r, a), at(r, b), at(r + 1, b), at(r + 1, a), out, steel * rings[r][2]);
			}
		}
		for (int k = 0; k < Round; ++k) { const float a = Tau * f(k) / Round, b = Tau * f(k + 1) / Round; const V3 down{0, 0, -1}; const int32_t i = put(m, {-0.5f, 0, 22.5f}, down, steel * 0.3f), j = put(m, {std::cos(a) * 17.5f - 0.5f, std::sin(a) * 16.4f, 20.4f}, down, steel * 0.5f), l = put(m, {std::cos(b) * 17.5f - 0.5f, std::sin(b) * 16.4f, 20.4f}, down, steel * 0.5f); face(m, i, j, l); }
		break;
	}
	case Kit::Shield:  // pointed at the foot, painted, with an iron rim. It looks along X
	{
		constexpr int Rows = 8;
		auto half = [](float t) { return t < 0.45f ? 25.0f : 25.0f * std::sqrt(std::max(0.0f, 1 - (t - 0.45f) * (t - 0.45f) / 0.3025f)); };
		auto at = [&](int r, float side, float off) { const float t = f(r) / Rows, w = half(t) * side; return V3{off - w * w * 0.006f, w, 33 - 72 * t}; };
		for (int r = 0; r < Rows; ++r)
		{
			for (int c = 0; c < 4; ++c)
			{
				const float a = f(c) / 2 - 1, b = f(c + 1) / 2 - 1;
				const V3 out = unit(V3{1, (a + b) * 0.16f, 0});
				quad(m, at(r, a, 1.5f), at(r, b, 1.5f), at(r + 1, b, 1.5f), at(r + 1, a, 1.5f), out, white * (c == 1 || c == 2 ? 1.0f : 0.72f));
				quad(m, at(r, a, 0), at(r, b, 0), at(r + 1, b, 0), at(r + 1, a, 0), out * -1, pale);
			}
			for (const float side : {-1.0f, 1.0f}) { limb(m, at(r, side, 0.7f), at(r + 1, side, 0.7f), 1.3f, 1.3f, 4, steel); }
		}
		limb(m, at(0, -1, 0.7f), at(0, 0, 0.7f), 1.3f, 1.3f, 4, steel); limb(m, at(0, 0, 0.7f), at(0, 1, 0.7f), 1.3f, 1.3f, 4, steel);
		blob(m, d, {2, 0, 8}, {4, 6, 6}, 4, 8, steel * 1.3f, 0.01f);
		break;
	}
	case Kit::Spear:
		limb(m, {0, 0, -95}, {0, 0, 130}, 1.7f, 1.5f, 5, pale);
		limb(m, {0, 0, 128}, {0, 0, 138}, 1.9f, 3.6f, 4, steel * 1.3f); limb(m, {0, 0, 138}, {0, 0, 160}, 3.6f, 0.2f, 4, steel * 1.7f);
		break;
	case Kit::Bow:  // the string is at minus X
		limb(m, {0, 0, 0}, {-17, 0, 78}, 1.7f, 0.7f, 5, pale, {5, 0, 0}); limb(m, {0, 0, 0}, {-17, 0, -78}, 1.7f, 0.7f, 5, pale, {5, 0, 0});
		limb(m, {-17, 0, 78}, {-17, 0, -78}, 0.35f, 0.35f, 3, canvas);
		break;
	case Kit::Sword:
	{
		// The edges look along X. A ridge runs down the middle of each side, so that one half of it is always brighter.
		limb(m, {0, 0, -10}, {0, 0, 7}, 1.35f, 1.6f, 8, oak); blob(m, d, {0, 0, -11.5f}, {2.3f, 1.7f, 2.3f}, 5, 8, steel * 1.1f, 0.01f);
		for (float z = -7.5f; z < 6; z += 2.6f) { limb(m, {0, 0, z}, {0, 0, z + 0.5f}, 1.85f, 1.85f, 8, oak * 0.55f); }
		for (const float side : {-1.0f, 1.0f}) { limb(m, {0, 0, 8}, {side * 9.5f, 0, 10}, 1.25f, 0.9f, 6, steel * 0.9f, {0, 0, -0.8f}); blob(m, d, {side * 9.8f, 0, 10}, {1.3f, 1.3f, 1.3f}, 4, 6, steel, 0.01f); }
		const float rows[][2] = {{8, 2.5f}, {30, 2.35f}, {60, 2.05f}, {80, 1.7f}, {91, 0.05f}};
		for (size_t r = 0; r + 1 < std::size(rows); ++r)
		{
			for (const float side : {-1.0f, 1.0f})
			{
				for (const float edge : {-1.0f, 1.0f})
				{
					const float a = rows[r][1], b = rows[r + 1][1];
					quad(m, {0, side * a * 0.24f, rows[r][0]}, {edge * a, 0, rows[r][0]}, {edge * b, 0, rows[r + 1][0]}, {0, side * b * 0.24f, rows[r + 1][0]}, unit(V3{edge * 0.45f, side, 0}), steel * (edge > 0 ? 2.3f : 1.7f));
				}
			}
		}
		break;
	}
	case Kit::Staff:  // cut from a hedge, and smoothed by the hand that carries it
		limb(m, {0, 0, -70}, {1.5f, 0.5f, 20}, 1.9f, 2.1f, 6, pale); limb(m, {1.5f, 0.5f, 20}, {0, 0, 88}, 2.1f, 2.7f, 6, pale); blob(m, d, {0, 0, 90}, {3.4f, 3.4f, 4}, 4, 6, pale * 0.8f, 0.05f);
		break;
	case Kit::Axe:  // the edge looks along X
		limb(m, {0, 0, -14}, {0, 0, 52}, 1.5f, 1.7f, 5, oak * 1.5f); plank(m, d, {1, 0, 46}, {4, 2, 5}, steel); plank(m, d, {8, 0, 46}, {4, 1.1f, 8}, steel * 1.5f); plank(m, d, {12, 0, 46}, {1.5f, 0.4f, 10.5f}, steel * 2.4f);
		break;
	case Kit::Fist: case Kit::OtherFist:  // closed about something that runs along Z. The knuckles look along X, and the arm comes from behind
	{
		const V3 nail = white * 1.12f;
		std::vector<figure::Lump> l{{{-3.4f, 2.4f, 2.6f}, {1.6f, 3.1f, 2.9f}, 2.1f, 1.9f, 1, 1}, {{-3.4f, 2.4f, 0}, {1.6f, 3.2f, 0}, 2.2f, 2.0f, 1, 1}, {{-3.4f, 2.3f, -2.4f}, {1.4f, 3.0f, -2.9f}, 2.1f, 1.8f, 1, 1}, {{-9, 1.6f, -0.6f}, {-3.6f, 2.2f, 0}, 2.5f, 2.7f, 0.85f, 1}};
		for (int k = 0; k < 4; ++k)
		{
			const float z = 3.5f - 2.3f * f(k), r = k == 3 ? 0.98f : 1.16f, in = k == 3 ? 0.9f : 1.0f;
			l.push_back({{1.5f, 3.4f, z}, {3.5f * in, 1.3f, z}, r * 1.08f, r, 1, 1}); l.push_back({{3.5f * in, 1.3f, z}, {2.9f * in, -2.2f, z}, r, r * 0.95f, 1, 1}); l.push_back({{2.9f * in, -2.2f, z}, {0.2f, -3.0f, z}, r * 0.95f, r * 0.82f, 1, 1, nail});
		}
		l.push_back({{-3.6f, 0.9f, 3.0f}, {-2.6f, -2.0f, 4.6f}, 1.7f, 1.35f, 1, 1}); l.push_back({{-2.6f, -2.0f, 4.6f}, {1.0f, -3.1f, 4.9f}, 1.3f, 1.05f, 1, 1, nail});
		m = figure::sculpt(l, 0.5f, 0.55f);
		if (which == Kit::OtherFist)
		{
			for (V3& p : m.at) { p.y = -p.y; }
			for (V3& n : m.out) { n.y = -n.y; }
			for (size_t t = 0; t + 2 < m.faces.size(); t += 3) { std::swap(m.faces[t + 1], m.faces[t + 2]); }
		}
		break;
	}
	case Kit::Sleeve:  // from the wrist at the origin to the elbow up Z, wool with a leather band at the wrist
		limb(m, {0, 0, -1}, {0, 0, 12}, 3.7f, 4.6f, 12, white); limb(m, {0, 0, 12}, {0, 0, 34}, 4.6f, 6.2f, 12, white);
		limb(m, {0, 0, 0}, {0, 0, 7}, 4.15f, 4.6f, 12, white * 0.45f); limb(m, {0, 0, -1.2f}, {0, 0, 0.2f}, 3.5f, 4.3f, 12, white * 0.6f); limb(m, {0, 0, 6.8f}, {0, 0, 8}, 4.8f, 4.4f, 12, white * 0.35f);
		break;
	case Kit::Pole:
		limb(m, {0, 0, -120}, {0, 0, 330}, 2.2f, 1.8f, 6, pale); blob(m, d, {0, 0, 334}, {4.5f, 4.5f, 6}, 4, 6, {0.5f, 0.33f, 0.08f}, 0.02f);
		break;
	case Kit::Flag:  // hinged at the pole. The next strip hangs from its far edge
	{
		constexpr int Cells = 4;
		for (int r = 0; r < 8; ++r)
		{
			for (int c = 0; c < Cells; ++c)
			{
				auto at = [&](int x, int z) { return V3{FlagWide * f(x) / Cells, 0, -FlagHigh * f(z) / 8}; };
				for (const float way : {1.0f, -1.0f}) { quad(m, at(c, r) + V3{0, way * 0.4f, 0}, at(c + 1, r) + V3{0, way * 0.4f, 0}, at(c + 1, r + 1) + V3{0, way * 0.4f, 0}, at(c, r + 1) + V3{0, way * 0.4f, 0}, {0, way, 0}, white * (r == 0 || r == 7 ? 0.55f : 1.0f)); }
			}
		}
		break;
	}
	case Kit::Arrow:
		limb(m, {-35, 0, 0}, {35, 0, 0}, 0.9f, 0.9f, 3, pale * 1.5f); limb(m, {35, 0, 0}, {43, 0, 0}, 2, 0.1f, 3, steel); limb(m, {-36, 0, 0}, {-24, 0, 0}, 3.2f, 1, 3, canvas * 1.3f);
		break;
	default: break;
	}
	return m;
}

std::vector<Held> hands(Grip grip, float swing, float across, float drawn, float sway)
{
	std::vector<Held> all;
	swing = std::clamp(swing, 0.0f, 1.0f); across = std::clamp(across, 0.0f, 1.0f);
	// Something held at a place, along a line, with its edge as near to a direction as can be.
	auto stand = [](V3 at, V3 along, V3 edge) { const V3 z = unit(along), x = unit(edge - z * dot(edge, z)); return Joint{x, cross(z, x), z, at}; };
	// A closed hand there, and the sleeve that it comes out of.
	auto close = [&](V3 at, V3 along, V3 elbow, bool left)
	{
		const Joint fist = stand(at, along, at - elbow);
		const V3 wrist = fist.point({-8, left ? -1.6f : 1.6f, -0.6f});
		all.push_back({left ? Kit::OtherFist : Kit::Fist, fist});
		all.push_back({Kit::Sleeve, stand(wrist, elbow - wrist, {0, 0, 1})});
	};
	const V3 down{0, 0, sway};
	switch (grip)
	{
	case Grip::Fists:
		// The right one does the work, and both come up to keep something off.
		for (const bool left : {true, false})
		{
			const float out = left ? 0 : swing, side = left ? -1.0f : 1.0f;
			const V3 at = V3{44 + 24 * out - 4 * across + (left ? 6.0f : 0.0f), side * (18 - 12 * out - 6 * across), -20 + 10 * out + 10 * across} + down;
			close(at, {0.25f, -side * (0.55f + 0.5f * out), 0.8f - 0.5f * out}, {12 + 14 * out, side * (27 - 6 * out), -46 + 10 * out + 8 * across}, left);
		}
		break;
	case Grip::Bow:
	{
		const V3 at = V3{60, -8, -12} + down, along = mix(V3{0, 0.25f, 0.97f}, V3{0.1f, 0.98f, 0.2f}, across);
		all.push_back({Kit::Bow, stand(at, along, {1, 0, 0})});
		close(at, along, {10, -27, -42}, true);
		if (drawn >= 0 && across < 0.3f)
		{
			const V3 nock = at + V3{-17 - 11 * std::min(1.0f, drawn), 3, 1};
			all.push_back({Kit::Arrow, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, nock + V3{34, 0, 2}}});
			close(nock, {0, -0.2f, 1}, {8, 30, -36}, false);
		}
		break;
	}
	case Grip::SpearAndShield:
	{
		const V3 at = V3{40 + 40 * swing, 25 - 9 * swing, -22 + 3 * swing} + down, along{1, -0.09f + 0.04f * swing, 0.07f};
		all.push_back({Kit::Spear, stand(at, along, {0, 0, 1})});
		close(at, along, {at.x - 30, 33, at.z - 20}, false);
		all.push_back({Kit::Shield, Joint::make(V3{52 - 4 * across, -34 + 26 * across, -48 + 22 * across} + down, 0, 4, -14 * (1 - across))});
		break;
	}
	default:
	{
		// Up over the right shoulder, down across to the left, and back. Or held across.
		const bool stick = grip == Grip::Staff;
		const V3 rest = stick ? V3{0.86f, -0.2f, 0.42f} : V3{0.72f, 0.02f, 0.69f};
		const V3 at = mix(mix(V3{49, 27, -21}, V3{60, 0, -18}, swing), V3{47, 17, -13}, across) + down;
		const V3 along = mix(mix(rest, V3{0.72f, -0.68f, -0.14f}, swing), stick ? V3{0.2f, -0.95f, 0.2f} : V3{0.25f, -0.9f, 0.4f}, across);
		const V3 edge = mix(mix(V3{0.75f, -0.5f, -0.5f}, V3{0.3f, -0.6f, -0.8f}, swing), V3{0.7f, 0, -0.7f}, across);
		Joint held = stand(at, along, edge);
		const Kit which = stick ? Kit::Staff : grip == Grip::Axe ? Kit::Axe : Kit::Sword;
		if (grip == Grip::Knife) { held.x = held.x * 0.75f; held.y = held.y * 0.8f; held.z = held.z * 0.42f; held.at = held.at + held.z * 7; }
		all.push_back({which, held});
		close(at, along, {16 + 12 * swing, 31 - 8 * swing, -47 + 6 * across}, false);
		if (stick && across > 0.4f) { close(at + unit(along) * 34, along, {14, -28, -40}, true); }
		break;
	}
	}
	return all;
}

Mesh gear(Gear which)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(which) + 41);
	switch (which)
	{
	case Gear::Tent:  // a soldier's: canvas over a ridge, closed at the back and open in front
	{
		const float deep = 165, wide = 125, tall = 175;
		for (const float s : {-1.0f, 1.0f})
		{
			const V3 out = unit(V3{0, s * tall, wide});
			for (int c = 0; c < 4; ++c)
			{
				const float a = -deep + deep * 0.5f * f(c), b = a + deep * 0.5f, sagA = 12 * (1 - a * a / deep / deep), sagB = 12 * (1 - b * b / deep / deep);
				const V3 tint = canvas * d(0.9f, 1.1f);
				for (const float in : {0.0f, 2.0f}) { quad(m, V3{a, 0, tall - sagA} - out * in, V3{b, 0, tall - sagB} - out * in, V3{b, s * (wide * 0.55f - 8), tall * 0.42f} - out * in, V3{a, s * (wide * 0.55f - 8), tall * 0.42f} - out * in, in > 0 ? out * -1 : out, in > 0 ? tint * 0.4f : tint * 1.05f); quad(m, V3{a, s * (wide * 0.55f - 8), tall * 0.42f} - out * in, V3{b, s * (wide * 0.55f - 8), tall * 0.42f} - out * in, V3{b, s * wide, 2} - out * in, V3{a, s * wide, 2} - out * in, in > 0 ? out * -1 : out, in > 0 ? tint * 0.4f : tint * 0.9f); }
			}
			const V3 back{-1, 0, 0};
			const int32_t i = put(m, {-deep, 0, tall}, back, canvas), j = put(m, {-deep - 8, 0, 2}, back, canvas * 0.8f), k = put(m, {-deep - 8, s * wide, 2}, back, canvas * 0.85f);
			face(m, i, j, k);
			for (const float way : {1.0f, -1.0f}) { const int32_t a = put(m, {deep, 0, tall}, V3{way, 0, 0}, canvas), b = put(m, {deep + 5, s * wide, 2}, V3{way, 0, 0}, canvas * 0.85f), c = put(m, {deep + 40, s * wide * 0.7f, 4}, V3{way, 0, 0}, canvas * 0.95f); face(m, a, b, c); }
			for (const float e : {-1.0f, 1.0f}) { limb(m, {e * deep, s * wide, 20}, {e * deep * 1.1f, s * (wide + 50), 0}, 1, 1, 3, canvas * 0.7f); }
		}
		for (const float e : {-1.0f, 1.0f}) { limb(m, {e * deep, 0, 0}, {e * deep, 0, tall + 14}, 4, 3.5f, 5, pale); }
		plank(m, d, {-20, 50, 7}, {85, 32, 6}, {0.2f, 0.1f, 0.06f}); plank(m, d, {deep + 50, -80, 20}, {28, 20, 19}, pale * 0.7f, 0.4f);
		break;
	}
	case Gear::Pavilion:  // the captain's: round, in the army's colours
	{
		constexpr int Round = 16;
		const float wall = 215, rim = 250, tall = 430, low = 205;
		for (int k = 0; k < Round; ++k)
		{
			if (k == 0 || k == Round - 1) { continue; }  // the door, to the front
			const float a = Tau * f(k) / Round, b = Tau * f(k + 1) / Round;
			const V3 tint = k % 2 ? white : white * 0.5f, out = round(a + Tau / Round / 2, 1);
			quad(m, round(a, wall + 12, 2), round(b, wall + 12, 2), round(b, wall, low), round(a, wall, low), out, tint); quad(m, round(a, wall + 9, 2), round(b, wall + 9, 2), round(b, wall - 3, low), round(a, wall - 3, low), out * -1, tint * 0.35f);
		}
		for (int k = 0; k < Round; ++k)
		{
			const float a = Tau * f(k) / Round, b = Tau * f(k + 1) / Round;
			const V3 tint = k % 2 ? white : white * 0.5f, out = unit(round(a + Tau / Round / 2, 0.8f, 0.9f));
			const float rings[][2] = {{rim, low - 14}, {150, 268}, {60, 360}, {4, tall}};
			for (int r = 0; r < 3; ++r) { quad(m, round(a, rings[r][0], rings[r][1]), round(b, rings[r][0], rings[r][1]), round(b, rings[r + 1][0], rings[r + 1][1]), round(a, rings[r + 1][0], rings[r + 1][1]), out, tint * (0.9f + 0.08f * f(r))); quad(m, round(a, rings[r][0], rings[r][1] - 3), round(b, rings[r][0], rings[r][1] - 3), round(b, rings[r + 1][0], rings[r + 1][1] - 3), round(a, rings[r + 1][0], rings[r + 1][1] - 3), out * -1, tint * 0.35f); }
			quad(m, round(a, rim, low - 14), round(b, rim, low - 14), round(b, rim + 2, low - 36), round(a, rim + 2, low - 36), round(a, 1), k % 2 ? white * 0.5f : white);
			if (k % 2) { limb(m, round(a, rim - 4, low - 10), round(a, rim + 140, 0), 1, 1, 3, canvas * 0.7f); }
		}
		limb(m, {0, 0, 0}, {0, 0, tall + 60}, 7, 4, 6, pale); blob(m, d, {0, 0, tall + 64}, {9, 9, 12}, 4, 6, {0.5f, 0.33f, 0.08f}, 0.02f);
		plank(m, d, {20, 40, 74}, {70, 45, 3}, pale); for (const float x : {-35.0f, 75.0f}) { for (const float y : {5.0f, 75.0f}) { limb(m, {x, y, 0}, {x, y, 72}, 3, 3, 4, oak); } }
		plank(m, d, {20, 40, 78}, {34, 24, 0.5f}, canvas * 1.3f, 0.2f);  // a map
		break;
	}
	case Gear::Fire:
		for (int k = 0; k < 9; ++k) { const float a = Tau * f(k) / 9; block(m, d, round(a, 52, 5), {d(9, 13), d(10, 14), 9}, a, {0.2f, 0.19f, 0.17f}, 0.05f, {0, 0, 1}, 0); }
		for (int k = 0; k < 5; ++k) { const float a = Tau * f(k) / 5 + 0.3f; limb(m, round(a, 40, 3), round(a + 2.9f, 6, 30), 5, 4, 5, oak * 0.5f); }
		for (const float x : {-62.0f, 62.0f}) { limb(m, {x, 0, 0}, {x, 0, 105}, 3, 2.5f, 4, oak); }
		limb(m, {-70, 0, 103}, {70, 0, 103}, 2.2f, 2.2f, 4, oak); limb(m, {0, 0, 103}, {0, 0, 72}, 0.8f, 0.8f, 3, steel * 0.5f);
		limb(m, {0, 0, 42}, {0, 0, 70}, 17, 20, 9, steel * 0.35f);
		for (int k = 0; k < 4; ++k) { const float a = Tau * f(k) / 4 + 0.6f; const V3 mid = round(a, 190, 16), along = round(a + Tau / 4, 80); limb(m, mid - along, mid + along, 17, 15, 7, oak * 1.6f); }
		break;
	case Gear::Cannon:  // short, fat and new, on a cart's wheels
		limb(m, {-75, 0, 78}, {85, 0, 98}, 19, 15, 10, {0.12f, 0.1f, 0.075f}); limb(m, {83, 0, 97.8f}, {92, 0, 99}, 18, 18, 10, {0.16f, 0.13f, 0.09f}); limb(m, {92.2f, 0, 99}, {92.6f, 0, 99}, 10, 0.1f, 9, {0.01f, 0.01f, 0.01f});
		for (const float x : {-50.0f, 0.0f, 45.0f}) { limb(m, {x - 3, 0, 86 + x * 0.12f}, {x + 3, 0, 87 + x * 0.12f}, 20.5f - x * 0.02f, 20.5f - x * 0.02f, 10, {0.17f, 0.135f, 0.09f}); }
		blob(m, d, {-82, 0, 77}, {11, 11, 11}, 4, 7, {0.13f, 0.1f, 0.075f}, 0.02f);
		for (const float s : {-1.0f, 1.0f}) { wheel(m, d, {0, s * 52, 62}, 60, oak * 1.2f); limb(m, {20, s * 22, 70}, {-210, s * 16, 8}, 8, 7, 5, pale); }
		limb(m, {0, -58, 62}, {0, 58, 62}, 6, 6, 6, oak);
		for (int k = 0; k < 6; ++k) { blob(m, d, V3{-40 + 24 * f(k % 3), 125 + 12 * f(k / 3), 11 + 19 * f(k / 3)}, {12, 12, 12}, 5, 8, {0.13f, 0.12f, 0.115f}, 0.02f); }
		break;
	case Gear::Cart:
		plank(m, d, {0, 0, 78}, {130, 62, 4}, pale);
		for (const float s : {-1.0f, 1.0f}) { plank(m, d, {0, s * 62, 100}, {130, 3, 20}, pale * 0.8f); wheel(m, d, {-20, s * 76, 58}, 56, oak * 1.3f); limb(m, {120, s * 34, 76}, {330, s * 30, 92}, 5, 4, 5, pale); }
		for (int k = 0; k < 7; ++k) { blob(m, d, {-95 + 32 * f(k % 6), d(-26, 26), 100 + (k == 6 ? 30.0f : 0.0f)}, {31, 27, 20}, 5, 8, canvas * d(0.55f, 0.8f), 0.08f); }
		limb(m, {95, -25, 84}, {95, -25, 145}, 24, 24, 10, oak * 1.8f);
		break;
	case Gear::Stakes:
		for (int k = 0; k < 7; ++k) { const float y = -150 + 50 * f(k) + d(-6, 6); limb(m, {-50, y, -10}, {55 + d(-8, 8), y + d(-9, 9), 125 + d(-12, 12)}, 7, 5.5f, 5, pale * d(0.6f, 0.9f)); const V3 tip{55, y, 125}; limb(m, tip, tip + V3{16, 0, 21}, 5.5f, 0.4f, 5, pale * 1.5f); }
		limb(m, {8, -175, 66}, {8, 175, 62}, 6, 6, 5, pale * 0.6f);
		break;
	case Gear::Ladder:  // its foot is 1.6 m out from the wall, and it reaches 5.6 m up
		for (const float s : {-1.0f, 1.0f}) { limb(m, {-160, s * 24, 0}, {0, s * 21, 565}, 4.5f, 3.8f, 5, pale); }
		for (int k = 0; k < 17; ++k) { const float t = (f(k) + 0.7f) / 17.6f; const V3 mid{-160 + 160 * t, 0, 565 * t}; limb(m, mid - V3{0, 27, 0}, mid + V3{0, 27, 0}, 2.6f, 2.6f, 4, pale * 0.8f); }
		break;
	case Gear::Shroud:  // somebody under a blanket, for whoever comes to fetch them
		blob(m, d, {-62, 0, 10}, {17, 14, 15}, 5, 8, canvas * 0.9f, 0.05f); blob(m, d, {-10, 0, 9}, {55, 25, 15}, 5, 9, canvas * 0.8f, 0.08f); blob(m, d, {58, 0, 7}, {42, 18, 12}, 5, 8, canvas * 0.75f, 0.08f);
		break;
	case Gear::Mound:  // earth, and a spear for a marker with a helmet on it
		blob(m, d, {0, 0, 0}, {105, 48, 34}, 6, 11, earth, 0.12f); limb(m, {-95, 0, 0}, {-95, 3, 128}, 2.2f, 1.8f, 5, pale); blob(m, d, {-95, 3, 130}, {13, 13, 11}, 5, 9, steel, 0.02f);
		for (int k = 0; k < 8; ++k) { const float a = d(0, Tau); blob(m, d, {std::cos(a) * 88, std::sin(a) * 44, 6}, {9, 8, 7}, 3, 5, {0.2f, 0.19f, 0.17f}, 0.15f); }
		break;
	default: break;
	}
	return m;
}

// ---------------------------------------------------------------- how they move
Pose pose(Way way, Arm arm, float stride, float time, float seed)
{
	using figure::Doing;
	using P = Pose;
	Pose p = figure::pose(way == Way::March || way == Way::Run ? Doing::Walk : way == Way::Sit ? Doing::Sit : way == Way::Eat ? Doing::Eat : way == Way::Talk ? Doing::Talk : way == Way::Fallen ? Doing::Lie : Doing::Stand, stride, time, seed);
	auto& v = p.v;
	const bool bow = arm == Arm::Bow;
	switch (way)
	{
	case Way::Stand:
		if (!bow) { v[P::ShoulderR] = 24; v[P::ElbowR] = 62; v[P::OutR] = 10; }  // a hand on the spear, which stands on the ground
		break;
	case Way::March: v[P::ShoulderR] = 8 + v[P::ShoulderR] * 0.12f; v[P::ElbowR] = bow ? 30 : 92; v[P::OutR] = 6; break;
	case Way::Run:
		for (const auto k : {P::HipL, P::HipR, P::KneeL, P::KneeR}) { v[static_cast<size_t>(k)] *= 1.5f; }
		v[P::ShoulderL] = v[P::ShoulderL] * 1.6f; v[P::ElbowL] = 78; v[P::ShoulderR] = 14 + v[P::ShoulderR] * 0.5f; v[P::ElbowR] = 74; v[P::Bend] = 14;
		break;
	case Way::Guard:
		v[P::HipL] = 26; v[P::KneeL] = 30; v[P::HipR] = -12; v[P::KneeR] = 18; v[P::Bend] = 8; v[P::ShoulderL] = 32; v[P::ElbowL] = 84; v[P::ShoulderR] = bow ? 16 : 6; v[P::ElbowR] = bow ? 40 : 78; v[P::OutR] = 14; v[P::Twist] = 14; v[P::Turn] = -14; v[P::Nod] = 4;
		break;
	case Way::Strike:
	{
		// Draw back slowly, thrust quickly, and hold the shield up meanwhile.
		const float t = time * 0.55f + seed * 3, k = t - std::floor(t), reach = k < 0.55f ? -ease(k / 0.55f) * 0.35f : k < 0.68f ? -0.35f + 1.35f * ease((k - 0.55f) / 0.13f) : 1 - ease((k - 0.68f) / 0.32f);
		v[P::HipL] = 30 + 10 * reach; v[P::KneeL] = 34 + 8 * reach; v[P::HipR] = -14 - 10 * reach; v[P::KneeR] = 20 - 10 * reach; v[P::Bend] = 10 + 12 * reach; v[P::Twist] = 20 - 34 * reach; v[P::Turn] = -v[P::Twist]; v[P::Nod] = 2;
		v[P::ShoulderR] = 2 + 66 * reach; v[P::ElbowR] = 92 - 74 * reach; v[P::OutR] = 12 - 8 * reach; v[P::ShoulderL] = 40 - 10 * reach; v[P::ElbowL] = 88;
		break;
	}
	case Way::Shoot:
	{
		const float t = time * 0.19f + seed * 5, k = t - std::floor(t), draw = k < 0.35f ? 0 : k < 0.72f ? ease((k - 0.35f) / 0.25f) : 0, up = k < 0.2f ? 0.25f : ease((k - 0.2f) / 0.15f);
		v[P::HipL] = 10; v[P::HipR] = -10; v[P::KneeL] = v[P::KneeR] = 6; v[P::SplayL] = v[P::SplayR] = 7; v[P::Twist] = 46; v[P::Turn] = -44; v[P::Nod] = -12; v[P::Bend] = -6 * up;
		v[P::ShoulderL] = 40 + 66 * up; v[P::OutL] = 34; v[P::ElbowL] = 6; v[P::ShoulderR] = 40 + 44 * up; v[P::OutR] = -18 + 46 * draw; v[P::ElbowR] = 50 + 92 * draw;
		break;
	}
	case Way::Climb:
	{
		const float s = wave(stride);
		v[P::Bend] = 10; v[P::Nod] = -14; v[P::ShoulderL] = 128 + 24 * s; v[P::ShoulderR] = 128 - 24 * s; v[P::ElbowL] = 34 - 22 * s; v[P::ElbowR] = 34 + 22 * s; v[P::HipL] = 48 - 36 * s; v[P::HipR] = 48 + 36 * s; v[P::KneeL] = 64 - 40 * s; v[P::KneeR] = 64 + 40 * s; v[P::Turn] = 0; v[P::Twist] = 4 * s;
		break;
	}
	case Way::Cheer:
	{
		const float hop = std::fabs(wave(time * 0.55f + seed));
		v[P::ShoulderR] = 150 + 18 * hop; v[P::ElbowR] = 16; v[P::OutR] = 16; v[P::Nod] = -16; v[P::KneeL] = v[P::KneeR] = 14 * (1 - hop); v[P::HipL] = v[P::HipR] = 7 * (1 - hop);
		break;
	}
	case Way::Fallen: v[P::SplayL] = 16; v[P::SplayR] = 9; v[P::OutL] = 30 + 30 * wave(seed); v[P::OutR] = 46; v[P::ElbowR] = 20; v[P::HipL] = 18; v[P::KneeL] = 30; v[P::Bend] = 0; break;
	default: break;
	}
	return p;
}

Joint weapon(const Body& body, Way way, Arm arm)
{
	const bool bow = arm == Arm::Bow;
	const Joint& hand = body.hand[bow ? 0 : 1];
	const V3 grip = hand.point({2, 0, -9});
	if (way == Way::Fallen) { return Joint::make({grip.x, grip.y + 24, 3}, -90, 0, 24); }
	if (bow) { return way == Way::Shoot ? Joint::make(grip, 0, 0, 0) : Joint::make(grip, way == Way::Run || way == Way::March ? 70.0f : 12.0f); }
	// Swing tips the point back over the shoulder, and below zero brings it down towards the front.
	float swing = 0;
	switch (way)
	{
	case Way::Stand: swing = -3; break;
	case Way::March: swing = 22; break;
	case Way::Run: swing = -52; break;
	case Way::Guard: swing = -68; break;
	case Way::Strike: swing = -87; break;
	case Way::Cheer: swing = 8; break;
	default: swing = -4; break;
	}
	return Joint::make(grip, swing);
}

Joint shield(const Body& body, Way way)
{
	switch (way)
	{
	case Way::Guard: case Way::Strike: return body.torso * Joint::make({36, -11, 24}, 0, 0, 6);
	case Way::Run: return body.torso * Joint::make({25, -24, 20}, 0, 0, -28);
	case Way::Fallen: return Joint::make({-20, -58, 4}, 82, 0, 40);
	default: return body.torso * Joint::make({-19, 0, 20}, 0, 0, 180);  // on the back
	}
}

// ---------------------------------------------------------------- where they stand
Field field(const Country& country, int settlement)
{
	const Country::Settlement& t = country.settlements[static_cast<size_t>(settlement)];
	const float cx = t.x + t.w / 2, cy = t.y + t.h / 2;
	Field best;
	float top = -1e9f;
	for (int k = 0; k < 48; ++k)
	{
		for (const float away : {62.0f, 85.0f, 115.0f, 150.0f})
		{
			const float a = Tau * f(k) / 48, c = std::cos(a), s = std::sin(a);
			const float reach = std::min(t.w / 2 / std::max(1e-3f, std::fabs(c)), t.h / 2 / std::max(1e-3f, std::fabs(s)));
			Field o;
			o.townX = cx + c * reach; o.townY = cy + s * reach;
			o.x = o.townX + c * away; o.y = o.townY + s * away; o.turn = a + Tau / 4;
			const float ax = std::cos(o.turn), ay = std::sin(o.turn);
			float worth = -away * 0.05f, low = 1e9f, high = -1e9f;
			for (int i = -4; i <= 4; ++i)
			{
				for (int j = -1; j <= 1; ++j)
				{
					const float x = o.x + ax * 29 * f(i) + c * 24 * f(j), y = o.y + ay * 29 * f(i) + s * 24 * f(j), z = country.height(x, y);
					low = std::min(low, z); high = std::max(high, z);
					if (country.toWater(x, y) < 6 || z < country.sea + 0.6f) { worth -= 14; }
					worth -= country.trees(x, y) * 9 + (country.toSettlement(x, y) < 12 ? 20.0f : 0.0f);
				}
			}
			worth -= (high - low) * 1.6f;
			const float road = country.toRoad(o.x, o.y);
			worth -= road > 60 ? (road - 60) * 0.05f : 0;  // where the road comes in, so that whoever comes along it finds them
			for (const Country::Landmark& l : country.landmarks) { if (std::hypot(l.x - o.x, l.y - o.y) < l.flat + 70) { worth -= 25; } }
			if (worth <= top) { continue; }
			top = worth;
			for (int side = 0; side < 2; ++side)
			{
				const float way = side ? 1.0f : -1.0f;
				o.campX[side] = o.x + ax * way * 92; o.campY[side] = o.y + ay * way * 92;
				o.gaze[side] = std::atan2(cy - o.campY[side], cx - o.campX[side]);
			}
			best = o;
		}
	}
	return best;
}

namespace
{
int fires(int men) { return std::clamp(men / 22, 3, 14); }
/** The fires stand in rows across the camp, with the tents behind them. */
void hearth(int k, int men, float& x, float& y) { const int across = std::max(2, (fires(men) + 1) / 2); x = k / across ? -13.5f : 5.0f; y = (f(k % across) - f(across - 1) / 2) * 10.5f; }
}  // namespace

std::vector<Thing> camp(int men, int guns, bool siege, uint32_t seed)
{
	std::vector<Thing> out;
	Dice d(seed * 7 + 3);
	const int n = fires(men), across = std::max(2, (n + 1) / 2);
	const float wide = f(across) * 10.5f;
	for (int k = 0; k < n; ++k)
	{
		float x = 0, y = 0;
		hearth(k, men, x, y);
		out.push_back({Gear::Fire, x, y, d(0, Tau)});
		// Three tents about each fire, all opening towards it.
		for (int i = 0; i < 3; ++i) { const float a = Tau * (0.5f + (f(i) - 1) * 0.17f) + d(-0.1f, 0.1f), r = d(5.0f, 5.5f); out.push_back({Gear::Tent, x + std::cos(a) * r, y + std::sin(a) * r, a + Tau / 2 + d(-0.1f, 0.1f)}); }
	}
	out.push_back({Gear::Pavilion, -27, 0, 0});
	for (int k = 0; k < 3; ++k) { out.push_back({Gear::Cart, -28 + d(-1.5f, 1.5f), (k == 2 ? -1.0f : 1.0f) * (9 + 4.5f * f(k % 2)) + d(-0.7f, 0.7f), d(1.2f, 1.9f)}); }
	for (int k = 0; k < 9; ++k) { const float y = (f(k) - 4) * std::max(5.0f, wide / 9 * 1.1f); if (k != 4) { out.push_back({Gear::Stakes, 15.5f + d(-0.6f, 0.6f), y, d(-0.12f, 0.12f)}); } }
	for (int k = 0; k < guns; ++k) { out.push_back({Gear::Cannon, siege ? 23.0f : -20.0f, siege ? (f(k) - f(guns - 1) / 2) * 7 : wide / 2 + 3 + 3.5f * f(k), siege ? 0 : Tau / 4}); }
	return out;
}

Soldier camper(int who, int men, float hour, float cheer, uint32_t seed)
{
	Soldier s;
	s.arm = who % 5 == 4 ? Arm::Bow : Arm::Spear;
	const float l = luck(seed, who), m = luck(seed, who, 1);
	const bool night = hour < 6 || hour > 21.5f;
	if (who == 0)  // the captain walks up and down before the tent, and sleeps in it
	{
		s.arm = Arm::Captain; s.x = -23; s.way = night ? Way::Gone : Way::Stand; s.yaw = 0;
		return s;
	}
	if (who % 11 == 1)  // on watch along the stakes, day and night
	{
		const int posts = std::max(1, men / 11);
		s.x = 13.4f; s.y = (f(who / 11) - f(posts - 1) / 2) * std::min(5.0f, 60 / f(posts)); s.yaw = (l - 0.5f) * 0.5f;
		return s;
	}
	if (night && l < 0.72f + 0.1f * (1 - cheer)) { s.way = Way::Gone; return s; }
	const int n = fires(men), at = who % n, seat = who / n;
	float x = 0, y = 0;
	hearth(at, men, x, y);
	if (seat < 8)  // on the logs round the fire
	{
		const float a = Tau * f(seat / 2) / 4 + 0.6f + (seat % 2 ? 0.17f : -0.17f);
		s.x = x + std::cos(a) * 1.9f; s.y = y + std::sin(a) * 1.9f; s.yaw = a + Tau / 2;
		const bool meal = (hour > 11.5f && hour < 13.5f) || (hour > 17.5f && hour < 20);
		s.way = meal || l < 0.3f ? Way::Eat : Way::Sit;
		return s;
	}
	// Or standing about in twos and threes.
	const int pair = (seat - 8) / 2;
	const float a = luck(seed, at * 50 + pair, 2) * Tau, r = 3.1f + 1.3f * luck(seed, at * 50 + pair, 3), b = (seat % 2 ? 0.0f : Tau / 2) + m * 0.4f + a;
	s.x = x + std::cos(a) * r + std::cos(b) * 0.55f; s.y = y + std::sin(a) * r + std::sin(b) * 0.55f; s.yaw = b + Tau / 2; s.way = l < 0.4f + 0.4f * cheer ? Way::Talk : Way::Stand;
	return s;
}

// ---------------------------------------------------------------- what they say
std::string word(const Mood& mood, uint32_t who, int turn)
{
	std::vector<const char*> l;
	auto add = [&](std::initializer_list<const char*> lines) { l.insert(l.end(), lines); };
	if (mood.captain)
	{
		if (mood.fight == 1) { add({"We fight at ten. Tell me where you will be standing, and then be there.", "I have counted them twice, and I like the second number better. What can you do?"}); }
		else if (mood.fight == 2) { add({"Over the wall in the morning. I would rather they opened the gate. You might tell them so."}); }
		else if (mood.siege) { add({"Nobody in there has done me any harm. I keep having to remind myself what we are here for.", "The wall will come down, or their patience will, or mine. What do you want?"}); }
		else if (mood.hungry) { add({"If you have brought food, you are the best person I have met all week. If you haven't, be quick."}); }
		else { add({"Say what you came to say. I have a great many people to feed.", "You are not one of mine, or I would know your name. What is it?"}); }
		if (mood.oath == 1) { add({"There you are. Eat something, and then tell me what you need."}); }
		if (mood.oath == 2) { add({"I know whose coat that is. You have some nerve. I like nerve. Talk."}); }
	}
	else
	{
		if (mood.road) { add({"Can't stop. If I stop, the row behind walks up my heels.", "They say it's only over that hill. They said that about the last hill.", "Mind the wheels at the back. The cannon doesn't turn for anybody."}); }
		if (mood.gate) { add({"In or out, please. Not both.", "Nobody has tried to get past me all day. I'm nearly sorry.", "People here don't look at us. I would look at us."}); }
		if (mood.fight == 1) { add({"At ten, in the morning. I keep thinking of things I should have said to my brother.", "See that one over there by their fire, with the red beard? I've been watching him all day. He's got a dog.", "I've sharpened it four times. It was sharp after the first.", "My hands are all right as long as I'm holding something."}); }
		if (mood.fight == 2) { add({"I'm on the second ladder. Nobody wants to be on the first, and nobody wants to say so.", "I can see people up there. Somebody's hanging out washing.", "They pulled lots for who goes up first. She's asleep already. I don't know how."}); }
		if (mood.siege) { add({"Every day we throw stones at them, and every night they sing at us. They're not bad.", "I grew up in a place with a wall like that. I try not to think about it.", "The cannon's mostly for the noise, if you ask me. Don't tell the gunner."}); }
		if (mood.hungry) { add({"There's soup. It's been the same soup since the day before yesterday.", "I dreamed about a pie. Not even a good one."}); }
		if (mood.oath == 2) { add({"That's their coat. You want to be careful, walking about in that.", "My cousin wears that coat. If you see him, tell him his mother's well."}); }
		if (mood.oath == 1) { add({"You're with us? Good. Sit anywhere that isn't wet.", "Stay near the flag when it starts. If you can't see the flag, stay near me."}); }
		if (mood.night && !mood.fight) { add({"Everybody's asleep but me and the owls.", "Look at that sky. I never looked up so much as I have since I joined."}); }
		if (mood.cheer < 0.3f) { add({"There were nine of us round this fire last week. Nobody asks.", "If you walked off over that hill tonight, I wouldn't see you go. I'm only saying."}); }
		else if (l.size() < 3) { add({"You'd be amazed how much of a war is looking for dry wood.", "I can mend boots, pluck a goose and sleep standing up. I couldn't do any of it in spring.", "Captain's all right. Shouts at the officers, never at us.", "My mother thinks I'm a cook. I am, some days."}); }
		if (mood.bow) { add({"People ask if I ever see who I hit. I tell them no."}); }
	}
	return l[(static_cast<size_t>(who) * 7u + static_cast<size_t>(turn)) % l.size()];
}
std::string shout(uint32_t who, int turn)
{
	static const char* const l[] = {"Shield up!", "Stay close! Don't chase them!", "Not now!", "Watch your left!", "Hold here! Just hold!", "Behind you!"};
	return l[(static_cast<size_t>(who) * 7u + static_cast<size_t>(turn)) % std::size(l)];
}
std::string thanks(uint32_t who, bool foe)
{
	static const char* const ours[] = {"You've stopped it. Look at that. You've stopped it.", "Is it over? Nobody's told me if it's over.", "Go and get Perrin, he's worse than me. Go on."};
	static const char* const theirs[] = {"You've got the wrong coat on. I don't care. Thank you.", "Why would you do that? No, don't stop.", "I won't tell them if you won't."};
	return foe ? theirs[who % std::size(theirs)] : ours[who % std::size(ours)];
}

// ---------------------------------------------------------------- battles
namespace
{
/** A ride out from the end of the line and back, t from 0 to 1, for whoever leads it. A runs back from the other army and B outwards from the middle. */
float between(float a, float b, float t) { return a + (b - a) * t; }
struct Ridden { float a = 0, b = 0, toA = -1, toB = 0; };
Ridden ride(float homeA, float homeB, float markA, float markB, float t)
{
	struct P2 { float a, b; };
	const float in = std::clamp(markB, homeB - 41, homeB);  // further in than that is further than a horse goes
	const std::array<P2, 11> way{{{homeA, homeB}, {homeA - 14, homeB - 0.5f}, {markA + 11, between(in, homeB, 0.3f)}, {markA, in}, {markA - 11, between(in, homeB, 0.15f)}, {markA - 19, between(in, homeB, 0.6f) + 4}, {markA - 17, homeB + 12}, {markA - 4, homeB + 19}, {homeA * 0.6f, homeB + 18}, {homeA + 3, homeB + 13}, {homeA + 7, homeB + 4}}};
	constexpr int N = 11, Fine = 8;
	auto at = [&](int i, float u)
	{
		const P2 &p = way[static_cast<size_t>((i + N - 1) % N)], &q = way[static_cast<size_t>(i % N)], &r = way[static_cast<size_t>((i + 1) % N)], &s = way[static_cast<size_t>((i + 2) % N)];
		auto one = [u](float w, float x, float y, float z) { return 0.5f * (2 * x + (y - w) * u + (2 * w - 5 * x + 4 * y - z) * u * u + (3 * x - w - 3 * y + z) * u * u * u); };
		return P2{one(p.a, q.a, r.a, s.a), one(p.b, q.b, r.b, s.b)};
	};
	std::array<P2, N * Fine + 1> path;
	std::array<float, N * Fine + 1> gone;
	gone[0] = 0;
	for (int i = 0; i <= N * Fine; ++i)
	{
		const size_t k = static_cast<size_t>(i);
		path[k] = at(i / Fine, f(i % Fine) / Fine);
		if (i) { gone[k] = gone[k - 1] + std::hypot(path[k].a - path[k - 1].a, path[k].b - path[k - 1].b); }
	}
	// Off from a stand, and pulled up again at the end.
	constexpr float Gather = 0.16f;
	t = std::clamp(t, 0.0f, 1.0f);
	const float full = 1 / (1 - Gather), part = t < Gather ? full * t * t / (2 * Gather) : t > 1 - Gather ? 1 - full * (1 - t) * (1 - t) / (2 * Gather) : full * (t - Gather / 2), want = part * gone.back();
	const size_t k = std::clamp<size_t>(static_cast<size_t>(std::lower_bound(gone.begin(), gone.end(), want) - gone.begin()), 1, path.size() - 1);
	const float u = (want - gone[k - 1]) / std::max(0.001f, gone[k] - gone[k - 1]), da = path[k].a - path[k - 1].a, db = path[k].b - path[k - 1].b, d = std::max(0.001f, std::hypot(da, db));
	return {between(path[k - 1].a, path[k].a, u), between(path[k - 1].b, path[k].b, u), da / d, db / d};
}
}

Soldier fighter(const Battle& battle, int side, int who, float minute)
{
	Soldier s;
	const int men = std::max(1, battle.men[side]);
	const float way = side ? 1.0f : -1.0f, l = luck(battle.seed, who, side), m = luck(battle.seed, who, side + 2), ahead = side ? Tau / 2 : 0.0f;
	s.yaw = ahead;
	const bool lost = battle.won != side;
	const int archers = men / 5, horses = horsemen(men), line = men - 1 - archers - horses, files = std::clamp(std::max(battle.men[0], battle.men[1]) / 4, 12, 58);
	float deep = 0, across = 0;
	if (who == 0) { s.arm = Arm::Captain; s.rides = true; deep = 15; across = 2; }
	else if (who <= line) { const int k = who - 1, full = std::min(files, line); across = (f(k % full) - f(full - 1) / 2) * 1.02f; deep = f(k / full) * 1.35f; }
	else if (who <= line + horses) { const int k = who - line - 1; s.rides = true; across = way * ((f(std::min(files, line)) - 1) * 0.51f + 9 + f(k % 3) * 1.9f); deep = 4 + f(k / 3) * 3.1f; }
	else { const int k = who - line - horses - 1, n = std::min(files, std::max(1, archers)); s.arm = Arm::Bow; across = (f(k % n) - f(n - 1) / 2) * 1.35f + 0.5f; deep = 8.5f + 1.7f * f(k / n); }
	across += (l - 0.5f) * 0.3f; deep += (m - 0.5f) * 0.3f;
	const float step = battle.pace;  // real seconds in a minute, so that nobody is faster than legs allow

	// Out of the camp to the line, across to the other army, to and fro, and then back again one way or another.
	const float home = 78, leave = FormsUp + 6 * l;
	const float push = ease((minute - Meets) / (Breaks - Meets)) * 7 * (battle.won ? -1.0f : 1.0f) + 1.6f * std::sin(minute * 0.9f + across * 0.12f) * ease((minute - Meets) / 3) * (1 - ease((minute - Breaks) / 2));
	const float front = Apart + deep, met = (s.arm == Arm::Spear ? 0.85f + deep * 0.9f : s.arm == Arm::Bow ? 15 + deep * 0.8f : 19);
	const float fall = lost ? 0.34f : 0.16f, when = Meets + 0.6f + (Breaks - Meets) * luck(battle.seed, who, side + 4) * (lost ? 0.96f : 0.9f);
	const bool falls = who > 0 && !s.rides && s.arm == Arm::Spear && luck(battle.seed, who, side + 6) < fall * 1.25f;
	if (minute < leave) { s.x = way * (home + deep); s.y = across; s.way = Way::Stand; return s; }
	const float walked = (minute - leave) * step * 1.25f, far = home + deep - front;
	if (walked < far) { s.x = way * (home + deep - walked); s.y = across; s.way = Way::March; return s; }
	s.y = across;
	if (minute < 0) { s.x = way * front; s.way = minute > -4 && s.arm != Arm::Captain ? Way::Guard : Way::Stand; return s; }
	if (s.rides && who > 0 && minute < Breaks + l * 1.5f)
	{
		// They wait at the end of the line, go out in a wedge, and come back to the same place.
		const int k = who - line - 1, now = charging(minute);
		const float lead = front - f(k / 3) * 3.1f, side2 = (f(k % 3) - 1) * 1.9f, homeB = std::fabs(across) - side2;
		s.x = way * front; s.way = Way::Guard;
		const float t = now < 0 ? 0 : (minute - Charges[now] - f(k / 3) * 0.1f - 0.02f * f(k % 3)) / ChargeTakes;
		if (t <= 0 || t >= 1) { return s; }
		const Ridden r = ride(lead, homeB, battle.marked[side] ? battle.markX[side] * way : 0.5f, battle.marked[side] ? battle.markY[side] * way : homeB - 14, t);
		// Turned with the way they are going, out of the shape they stood in and back into it.
		const float still = 1 - ease(t / 0.14f) * ease((1 - t) / 0.14f);
		const float a = r.a + still * (front - lead) + (1 - still) * r.toB * side2, b = r.b + still * side2 - (1 - still) * r.toA * side2;
		s.x = way * a; s.y = way * b; s.yaw = std::atan2(way * r.toB, way * r.toA); s.way = Way::Run;
		return s;
	}
	const float moment = falls ? std::min(minute, when) : minute, close = ease(moment / Meets);
	s.x = way * (front + (met - front) * close) + push * (falls ? ease((moment - Meets) / (Breaks - Meets)) : 1.0f);
	if (minute < Meets) { s.way = s.arm == Arm::Bow ? (close < 0.25f || close > 0.75f ? Way::Shoot : Way::March) : s.arm == Arm::Captain ? Way::March : minute > Meets * 0.45f ? Way::Run : Way::March; return s; }
	if (falls && minute >= when) { s.way = Way::Fallen; s.yaw = ahead + (m - 0.5f) * 2.4f; return s; }
	if (minute < Breaks + l * 1.5f)
	{
		if (s.arm == Arm::Bow) { s.way = Way::Shoot; }
		else if (s.arm == Arm::Captain) { s.way = Way::Stand; }
		else { s.x += way * 0.3f * std::sin(minute * 2.3f + l * 9); s.y += 0.25f * std::sin(minute * 1.7f + m * 9); s.way = deep < 2.4f ? Way::Strike : Way::Guard; s.yaw += (m - 0.5f) * 0.7f; }
		return s;
	}
	const float since = minute - Breaks - l * 1.5f;
	if (!lost) { s.way = since < 9 && s.arm != Arm::Captain ? Way::Cheer : Way::Stand; return s; }
	if (s.rides && who > 0) { s.x = way * front; }
	s.x += way * since * step * (3.1f + m) * (s.rides ? 2.2f : 1.0f); s.y += (l - 0.5f) * since * 4; s.yaw = ahead + Tau / 2; s.way = std::fabs(s.x) > 135 ? Way::Gone : Way::Run;
	return s;
}

std::vector<Foot> ladders(const TownMap& map, bool city, float nearX, float nearY, int most)
{
	std::vector<std::pair<float, Foot>> all;
	auto wall = [&](int x, int y) { return x >= 0 && y >= 0 && x < map.w && y < map.h && map.at(x, y) == Tile::Wall; };
	const int sides[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for (int y = 0; y < map.h; ++y)
	{
		for (int x = 0; x < map.w; ++x)
		{
			const bool edge = x == 0 || y == 0 || x == map.w - 1 || y == map.h - 1;
			if (city ? !wall(x, y) : !edge) { continue; }
			for (const auto& s : sides)
			{
				const int ox = x + s[0], oy = y + s[1];
				const bool out = ox < 0 || oy < 0 || ox >= map.w || oy >= map.h;
				if (!city && (!out || map.at(x, y) == Tile::Road || map.at(x, y) == Tile::Water)) { continue; }
				if (city)
				{
					if (out || wall(ox, oy) || map.at(ox, oy) != Tile::Grass) { continue; }
					// Away from the middle is outside.
					if ((f(ox) - f(map.w) / 2) * f(s[0]) + (f(oy) - f(map.h) / 2) * f(s[1]) < 40) { continue; }
				}
				// A wall fills its tile, and a fence runs along the middle of one.
				const float face = city ? 0.5f : 0.06f;
				const Foot at{(f(x) + 0.5f + f(s[0]) * face) * kTile, (f(y) + 0.5f + f(s[1]) * face) * kTile, f(s[0]), f(s[1])};
				all.push_back({std::hypot(at.x - nearX, at.y - nearY), at});
			}
		}
	}
	std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	std::vector<Foot> out;
	for (const auto& each : all)
	{
		bool clear = true;
		for (const Foot& o : out) { clear &= std::hypot(o.x - each.second.x, o.y - each.second.y) > 7.5f; }
		if (clear) { out.push_back(each.second); }
		if (static_cast<int>(out.size()) >= most) { break; }
	}
	return out;
}

Soldier climber(const Battle& battle, const std::vector<Foot>& feet, int who, float fromX, float fromY, float top, float minute)
{
	Soldier s;
	const int men = std::max(1, battle.men[battle.comes]), n = static_cast<int>(feet.size());
	const float l = luck(battle.seed, who, 1), m = luck(battle.seed, who, 2);
	if (n == 0) { s.way = Way::Gone; return s; }
	const Foot& at = feet[static_cast<size_t>(who % n)];
	const float awayX = fromX - at.x, awayY = fromY - at.y, far = std::max(1.0f, std::hypot(awayX, awayY)), dirX = awayX / far, dirY = awayY / far, sideX = -dirY, sideY = dirX;
	const float home = std::atan2(-dirY, -dirX), inwards = std::atan2(-at.outY, -at.outX);
	const bool won = battle.won == battle.comes;
	const int turn = who / n;
	s.yaw = home;
	s.arm = who == 0 ? Arm::Captain : who % 4 == 3 ? Arm::Bow : Arm::Spear;
	// Before: in a block between the camp and the wall.
	const float startX = fromX + sideX * (f(who % 30) - 14.5f) * 1.1f + dirX * f(who / 30) * 1.5f, startY = fromY + sideY * (f(who % 30) - 14.5f) * 1.1f + dirY * f(who / 30) * 1.5f;
	s.x = startX; s.y = startY;
	if (minute < 0) { s.way = minute > -4 ? Way::Guard : Way::Stand; return s; }
	if (who == 0) { s.x = fromX; s.y = fromY; s.rides = true; return s; }
	const float since = minute - Breaks - l * 1.5f;
	const float run = battle.pace * 2.6f;
	float toX = 0, toY = 0;
	if (s.arm == Arm::Bow) { toX = at.x + at.outX * (24 + 4 * m) + at.outY * (l - 0.5f) * 14; toY = at.y + at.outY * (24 + 4 * m) + at.outX * (l - 0.5f) * 14; }
	else { const float q = 2.6f + 0.85f * f(turn / 2) + 0.4f * l; toX = at.x + at.outX * q + at.outY * ((turn % 2) ? 0.7f : -0.7f); toY = at.y + at.outY * q + at.outX * ((turn % 2) ? 0.7f : -0.7f); }
	const float way = std::hypot(toX - startX, toY - startY), gone = minute * run;
	if (minute < Breaks + 2 && gone < way) { const float t = gone / way; s.x = startX + (toX - startX) * t; s.y = startY + (toY - startY) * t; s.way = Way::Run; return s; }
	s.x = toX; s.y = toY; s.yaw = inwards;
	const float reached = way / run;
	if (s.arm == Arm::Bow) { s.way = Way::Shoot; }
	else
	{
		// One after another up the ladder. Some go over the top, some come down faster than they went up.
		const float starts = std::max(reached, 6.0f) + f(turn) * 1.1f, up = (minute - starts) / 1.3f;
		const bool falls = m < (won ? 0.35f : 0.6f);
		const float high = falls ? 0.35f + 0.6f * l : 1.0f;
		if (starts < Breaks && up > 0)
		{
			if (up < high) { const float back = 1.6f * (1 - up); s.x = at.x + at.outX * (back + 0.25f); s.y = at.y + at.outY * (back + 0.25f); s.up = up * (top + 0.2f); s.way = Way::Climb; return s; }
			if (falls) { const float drop = (up - high) * 1.3f * battle.pace; s.x = at.x + at.outX * (1.9f + l) + at.outY * (m * 5 - 1.5f); s.y = at.y + at.outY * (1.9f + l) + at.outX * (m * 5 - 1.5f); s.up = std::max(0.0f, high * top - 4.9f * drop * drop); s.yaw = l * Tau; s.way = Way::Fallen; return s; }
			s.way = Way::Gone;  // over the wall, and out of sight
			return s;
		}
		s.way = Way::Guard;
	}
	if (since <= 0) { return s; }
	if (won) { s.way = Way::Cheer; return s; }
	s.x += (dirX * 3.1f + sideX * (l - 0.5f)) * since * battle.pace; s.y += (dirY * 3.1f + sideY * (l - 0.5f)) * since * battle.pace; s.yaw = home + Tau / 2; s.way = since * battle.pace * 3.1f > far + 60 ? Way::Gone : Way::Run;
	(void)men;
	return s;
}

Soldier keeper(const Battle& battle, const std::vector<Foot>& feet, int who, float top, float minute)
{
	Soldier s;
	if (feet.empty()) { s.way = Way::Gone; return s; }
	const Foot& at = feet[static_cast<size_t>(who) % feet.size()];
	const int turn = who / static_cast<int>(feet.size());
	const float aside = (turn % 2 ? 1.0f : -1.0f) * (1.05f + 1.05f * f(turn / 2)), l = luck(battle.seed, who, 9);
	s.x = at.x - at.outX * 0.95f + at.outY * aside; s.y = at.y - at.outY * 0.95f + at.outX * aside; s.up = top; s.yaw = std::atan2(at.outY, at.outX); s.arm = turn % 4 >= 2 ? Arm::Bow : Arm::Spear;
	const bool held = battle.won != battle.comes;
	if (minute > Breaks + 2 * l) { s.way = held ? Way::Cheer : Way::Gone; return s; }
	if (!held && minute > Meets + (Breaks - Meets) * (0.3f + l)) { s.way = Way::Gone; return s; }
	s.way = minute < 0 ? Way::Stand : s.arm == Arm::Bow ? Way::Shoot : minute > 6 ? Way::Strike : Way::Guard;
	return s;
}

// ---------------------------------------------------------------- gates and fences
std::vector<Gate> gates(const TownMap& map, bool city)
{
	std::vector<Gate> out;
	for (int side = 0; side < 4; ++side)
	{
		const bool row = side < 2, far = side % 2;
		const int length = row ? map.w : map.h, depth = row ? map.h : map.w;
		auto at = [&](int along, int in) { const int k = far ? depth - 1 - in : in; return row ? map.at(along, k) : map.at(k, along); };
		int line = 0;
		if (city)
		{
			// The outermost run of wall on this side.
			for (line = 0; line < depth / 2; ++line) { int n = 0; for (int a = 0; a < length; ++a) { n += at(a, line) == Tile::Wall; } if (n > length / 3) { break; } }
			if (line >= depth / 2) { continue; }
		}
		for (int a = 1; a < length;)
		{
			if (at(a, line) != Tile::Road || (city && at(a - 1, line) != Tile::Wall)) { ++a; continue; }
			int b = a;
			while (b < length && at(b, line) == Tile::Road) { ++b; }
			if (b - a <= 5 && (!city || (b < length && at(b, line) == Tile::Wall)))
			{
				const float mid = f(a + b) / 2 * kTile, in = (f(line) + (city ? 1.0f : 0.5f)) * kTile, deep = far ? f(depth) * kTile - in : in, away = far ? 1.0f : -1.0f;
				out.push_back(row ? Gate{mid, deep, 0, away, f(b - a) * kTile} : Gate{deep, mid, away, 0, f(b - a) * kTile});
			}
			a = b + 1;
		}
	}
	return out;
}

namespace
{
constexpr float GateHigh = 3.3f, DoorHigh = 2.1f, DoorWide = 1.1f;
V3 along(const Gate& g) { return {-g.outY, g.outX, 0}; }
V3 mid(const Gate& g, float z) { return {g.x, g.y, Street + z}; }
}  // namespace

Mesh gatehouse(const Gate& gate)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(gate.x * 3 + gate.y));
	const V3 side = along(gate), out{gate.outX, gate.outY, 0};
	const float turn = std::atan2(gate.outY, gate.outX), half = gate.wide / 2;
	for (const float s : {-1.0f, 1.0f})
	{
		for (const float o : {-0.8f, 0.8f}) { const V3 foot = mid(gate, -0.3f) + side * (s * (half + 0.22f)) + out * o; limb(m, foot, foot + V3{0, 0, 6.1f}, 0.2f, 0.17f, 7, pale * 0.55f); limb(m, foot + V3{0, 0, 4.9f}, foot + side * (s * -1.1f) + V3{0, 0, 3.8f + 0.0f}, 0.09f, 0.09f, 5, pale * 0.5f); }
		for (const float o : {-0.85f, 0.85f}) { plank(m, d, mid(gate, 4.55f) + out * o, {0.05f, half + 0.5f, 0.45f}, pale * 0.6f, turn); }
	}
	plank(m, d, mid(gate, 4.0f), {1.0f, half + 0.55f, 0.07f}, pale * 0.7f, turn);
	plank(m, d, mid(gate, GateHigh + 0.25f), {0.22f, half + 0.3f, 0.22f}, oak * 1.5f, turn);
	// A small roof of shingles over the walk.
	for (const float s : {-1.0f, 1.0f})
	{
		for (int r = 0; r < 4; ++r) { const float t = (f(r) + 0.5f) / 4; plank(m, d, mid(gate, 6.75f - 1.0f * t) + out * (s * 1.35f * t), {0.24f, half + 0.75f, 0.035f}, V3{0.13f, 0.1f, 0.075f} * d(0.85f, 1.15f), turn, unit(out * (s * 0.6f) + V3{0, 0, 1})); }
	}
	return m;
}

Mesh doors(const Gate& gate, bool shut)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(gate.x + gate.y * 5));
	const V3 side = along(gate), out{gate.outX, gate.outY, 0};
	const float half = gate.wide / 2;
	for (const float s : {-1.0f, 1.0f})
	{
		// Each leaf runs from its post to the middle, or back along the road inside.
		const V3 hinge = mid(gate, 0) + side * (s * half), way = shut ? side * -s : out * -1, face_ = shut ? out : side * s;
		const int planks = static_cast<int>(half / 0.3f);
		for (int k = 0; k < planks; ++k)
		{
			const float t = (f(k) + 0.5f) * half / f(planks);
			const bool small = s > 0 && half - t < DoorWide;  // the little door, which stands open
			const float low = small ? DoorHigh : 0.06f;
			plank(m, d, hinge + way * t + V3{0, 0, (GateHigh + low) / 2}, {half / f(planks) / 2, 0.05f, (GateHigh - low) / 2}, pale * d(0.45f, 0.6f), std::atan2(way.y, way.x));
		}
		for (const float z : {0.5f, 2.4f}) { const float end = s > 0 && z < DoorHigh ? half - DoorWide : half; plank(m, d, hinge + way * (end / 2) + face_ * 0.07f + V3{0, 0, z}, {end / 2, 0.025f, 0.07f}, steel * 0.45f, std::atan2(way.y, way.x)); }
		if (s > 0) { const V3 post = hinge + way * (half - DoorWide), leaf = unit(face_ * -1 + way * 0.25f); plank(m, d, post + leaf * (DoorWide / 2) + V3{0, 0, DoorHigh / 2}, {DoorWide / 2 - 0.03f, 0.035f, DoorHigh / 2 - 0.04f}, pale * 0.7f, std::atan2(leaf.y, leaf.x)); }
	}
	return m;
}

std::vector<Block> blocks(const Gate& gate, bool shut)
{
	std::vector<Block> out;
	const V3 side = along(gate);
	const float half = gate.wide / 2;
	auto size = [&](float across, float deep, float high) { return V3{std::fabs(side.x) * across + std::fabs(gate.outX) * deep, std::fabs(side.y) * across + std::fabs(gate.outY) * deep, high}; };
	for (const float s : {-1.0f, 1.0f}) { out.push_back({mid(gate, 3) + side * (s * (half + 0.22f)), size(0.2f, 1.0f, 3)}); }
	if (shut)
	{
		out.push_back({mid(gate, GateHigh / 2) - side * (half / 2), size(half / 2, 0.08f, GateHigh / 2)});
		const float rest = half - DoorWide;
		if (rest > 0.05f) { out.push_back({mid(gate, GateHigh / 2) + side * (DoorWide + rest / 2), size(rest / 2, 0.08f, GateHigh / 2)}); }
		out.push_back({mid(gate, (GateHigh + DoorHigh) / 2) + side * (DoorWide / 2), size(DoorWide / 2, 0.08f, (GateHigh - DoorHigh) / 2)});
	}
	return out;
}

namespace
{
/** Whether the fence stands on this tile of the border. */
bool fenced(const TownMap& map, int x, int y) { const Tile t = map.at(x, y); return t != Tile::Road && t != Tile::Water && t != Tile::Bridge; }
}  // namespace

Mesh fence(const TownMap& map, int x0, int y0, int w, int h)
{
	Mesh m;
	for (int side = 0; side < 4; ++side)
	{
		const bool row = side < 2, far = side % 2;
		const int length = row ? map.w : map.h;
		for (int a = 0; a < length; ++a)
		{
			const int x = row ? a : far ? map.w - 1 : 0, y = row ? (far ? map.h - 1 : 0) : a;
			if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h || !fenced(map, x, y)) { continue; }
			Dice d(static_cast<uint32_t>(x * 977 + y * 31 + side));
			const V3 way = row ? V3{1, 0, 0} : V3{0, 1, 0}, out = row ? V3{0, far ? 1.0f : -1.0f, 0} : V3{far ? 1.0f : -1.0f, 0, 0}, start{f(x) * kTile + (row ? 0 : kTile / 2), f(y) * kTile + (row ? kTile / 2 : 0), Street};
			for (int k = 0; k < 6; ++k)
			{
				const V3 foot = start + way * ((f(k) + 0.5f) * kTile / 6) + out * d(-0.05f, 0.05f), head = foot + V3{d(-0.05f, 0.05f), d(-0.05f, 0.05f), 3.1f + d(-0.25f, 0.2f)}, tint = pale * d(0.42f, 0.72f);
				limb(m, foot - V3{0, 0, 0.3f}, head, 0.17f, 0.155f, 5, tint); limb(m, head, head + V3{0, 0, 0.42f}, 0.155f, 0.01f, 5, tint * 1.7f);
			}
			limb(m, start + out * -0.2f + V3{0, 0, 2.0f}, start + out * -0.2f + way * kTile + V3{0, 0, 2.0f}, 0.08f, 0.08f, 5, pale * 0.5f);
			quad(m, start + out * -0.25f + V3{0, 0, FenceTop}, start + out * -0.25f + way * kTile + V3{0, 0, FenceTop}, start + out * -1.3f + way * kTile + V3{0, 0, FenceTop}, start + out * -1.3f + V3{0, 0, FenceTop}, {0, 0, 1}, pale * 0.7f);  // somewhere to stand behind it
			if (a % 2 == 0) { limb(m, start + out * -1.2f - V3{0, 0, 0.2f}, start + out * -1.2f + V3{0, 0, FenceTop}, 0.08f, 0.08f, 5, pale * 0.5f); }
		}
	}
	return m;
}

std::vector<Block> fenceBlocks(const TownMap& map)
{
	std::vector<Block> out;
	for (int side = 0; side < 4; ++side)
	{
		const bool row = side < 2, far = side % 2;
		const int length = row ? map.w : map.h;
		const float deep = far ? (f(row ? map.h : map.w) - 0.5f) * kTile : kTile / 2;
		for (int a = 0; a < length;)
		{
			auto on = [&](int k) { return fenced(map, row ? k : far ? map.w - 1 : 0, row ? (far ? map.h - 1 : 0) : k); };
			if (!on(a)) { ++a; continue; }
			int b = a;
			while (b < length && on(b)) { ++b; }
			const float middle = f(a + b) / 2 * kTile, half = f(b - a) / 2 * kTile;
			out.push_back(row ? Block{{middle, deep, Street + 1.7f}, {half, 0.2f, 1.75f}} : Block{{deep, middle, Street + 1.7f}, {0.2f, half, 1.75f}});
			// And the planks behind it, to stand on.
			const float planks = deep + (far ? -0.78f : 0.78f), up = Street + FenceTop - 0.05f;
			out.push_back(row ? Block{{middle, planks, up}, {half, 0.55f, 0.05f}} : Block{{planks, middle, up}, {0.55f, half, 0.05f}});
			a = b;
		}
	}
	return out;
}
}  // namespace hz::host
