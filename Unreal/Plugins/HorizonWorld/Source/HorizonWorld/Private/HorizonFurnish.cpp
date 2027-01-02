#include "HorizonFurnish.h"

#include "HorizonClay.h"

#include <algorithm>
#include <cmath>

namespace hz::masonry
{
namespace
{
using namespace clay;
const V3 oak{0.1f, 0.062f, 0.036f}, deal{0.24f, 0.15f, 0.08f}, iron{0.07f, 0.07f, 0.075f}, stone{0.26f, 0.24f, 0.21f}, linen{0.55f, 0.5f, 0.4f}, flame{1.0f, 0.6f, 0.22f}, ember{1.0f, 0.3f, 0.06f};
const V3 dyes[] = {{0.3f, 0.06f, 0.045f}, {0.07f, 0.13f, 0.28f}, {0.12f, 0.22f, 0.09f}, {0.36f, 0.24f, 0.07f}, {0.24f, 0.1f, 0.2f}, {0.34f, 0.3f, 0.24f}};
float f(int v) { return static_cast<float>(v); }

/** A frame to build in: X runs along the piece, Y towards the room from the wall behind it. */
struct Bench
{
	Mesh& m;
	Dice& d;
	V3 at(float a, float q, float z) const { return {a, q, z}; }
	void box(float a, float q, float z, float ha, float hb, float hz, V3 colour, float worn = 0.03f) { block(m, d, at(a, q, z), {ha, hb, hz}, 0, colour, worn, {0, 0, 1}, 0); }
	void rod(V3 from, V3 to, float r, V3 colour, int around = 5) { limb(m, from, to, r, r, around, colour); }
	void legs(float a, float b, float high, float r, V3 colour) { for (const float s : {-1.0f, 1.0f}) { for (const float t : {-1.0f, 1.0f}) { rod(at(s * a, t * b, 0), at(s * a, t * b, high), r, colour); } } }
	void lump(float a, float q, float z, V3 size, V3 colour, float bright = 1) { blob(m, d, at(a, q, z), size, 4, 7, colour, 0.06f, bright); }
};
}  // namespace

Standing stand(const Furn& piece, const Room& room)
{
	using K = FurnKind;
	const V3 at{piece.x + piece.w / 2, piece.y + piece.h / 2, f(room.floor) * Storey};
	// The pillow is at the near end, where the simulation puts people's heads.
	if (piece.kind == K::Bed || piece.kind == K::DoubleBed) { return {at, piece.h > piece.w ? Tau / 4 : 0.0f, std::max(piece.w, piece.h), std::min(piece.w, piece.h)}; }
	// Which wall is behind it.
	const float gaps[] = {piece.y - room.y, room.x + room.w - piece.x - piece.w, room.y + room.h - piece.y - piece.h, piece.x - room.x};
	int back = 0;
	for (int i = 1; i < 4; ++i) { if (gaps[i] < gaps[back] - 0.05f) { back = i; } }
	// Long things lie along their longer side, whichever wall is nearer.
	if (piece.kind != K::Hearth && piece.kind != K::Oven)
	{
		if (piece.w > piece.h * 1.15f && back % 2 == 1) { back = gaps[0] < gaps[2] ? 0 : 2; }
		if (piece.h > piece.w * 1.15f && back % 2 == 0) { back = gaps[3] < gaps[1] ? 3 : 1; }
	}
	return {at, Tau / 4 * f(back), back % 2 ? piece.h : piece.w, back % 2 ? piece.w : piece.h};
}

Work furnish(FurnKind kind, float long_, float deep, uint32_t seed)
{
	using K = FurnKind;
	Work to;
	Dice d(seed);
	Bench b{to.walls, d}, g{to.glow, d};
	const float w = long_ / 2, h = deep / 2;
	switch (kind)
	{
	case K::Bed: case K::DoubleBed:
	{
		Bench& e = b;
		const float l = w, s = h;  // the head is towards minus X
		const V3 wool = dyes[d.next() % 6];
		e.box(0, 0, 0.2f, l, s, 0.07f, oak * 1.6f);
		e.box(-l + 0.03f, 0, 0.45f, 0.035f, s, 0.45f, oak * 1.8f); e.box(l - 0.03f, 0, 0.3f, 0.035f, s, 0.3f, oak * 1.8f);
		for (const float a : {-l + 0.04f, l - 0.04f}) { for (const float t : {-s + 0.04f, s - 0.04f}) { e.rod(e.at(a, t, 0), e.at(a, t, a < 0 ? 1.02f : 0.68f), 0.045f, oak * 1.4f); } }
		e.box(0, 0, 0.33f, l - 0.08f, s - 0.04f, 0.09f, linen * 0.9f, 0.05f);
		e.box(l * 0.2f, 0, 0.35f, l * 0.76f, s + 0.015f, 0.1f, wool, 0.09f);
		e.box(-l * 0.52f, 0, 0.452f, 0.09f, s + 0.02f, 0.012f, linen * 1.15f);  // the sheet turned down
		const bool pair = kind == K::DoubleBed;
		for (int i = 0; i < (pair ? 2 : 1); ++i) { e.lump(-l + 0.27f, pair ? (f(i) - 0.5f) * s * 1.05f : 0, 0.48f, {0.16f, pair ? s * 0.45f : s * 0.72f, 0.085f}, linen * 1.25f); }
		break;
	}
	case K::Table: case K::Desk:
		for (int k = 0; k < 3; ++k) { b.box(0, (f(k) - 1) * h * 0.667f, 0.765f, w, h / 3 - 0.004f, 0.035f, deal * d(0.9f, 1.1f)); }
		b.legs(w - 0.08f, h - 0.08f, 0.74f, 0.04f, oak * 1.5f);
		for (float a = -w + 1.9f; a < w - 1.2f; a += 1.8f) { for (const float t : {-1.0f, 1.0f}) { b.rod(b.at(a, t * (h - 0.08f), 0), b.at(a, t * (h - 0.08f), 0.74f), 0.04f, oak * 1.5f); } } b.box(0, 0, 0.69f, w - 0.1f, h - 0.1f, 0.04f, oak * 1.6f);
		if (kind == K::Desk)
		{
			for (int k = 0; k < 4; ++k) { b.box(d(-w * 0.6f, w * 0.6f), d(-h * 0.5f, h * 0.5f), 0.803f + 0.004f * f(k), 0.1f, 0.14f, 0.002f, linen * d(1.1f, 1.4f)); }
			for (int k = 0; k < 3; ++k) { b.box(w * 0.7f, -h * 0.4f, 0.83f + 0.05f * f(k), 0.1f, 0.14f, 0.024f, dyes[d.next() % 6]); }
			b.rod(b.at(-w * 0.55f, -h * 0.4f, 0.8f), b.at(-w * 0.55f, -h * 0.4f, 0.86f), 0.03f, iron, 7); b.rod(b.at(-w * 0.55f, -h * 0.4f, 0.85f), b.at(-w * 0.5f, -h * 0.35f, 1.05f), 0.006f, linen * 1.4f, 3);
		}
		break;
	case K::Hearth:
	{
		// A hood of stones against the wall, all the way up, with a fire in front of a black back.
		b.box(0, 0.1f, 0.06f, w + 0.12f, h + 0.1f, 0.06f, stone * 0.9f);
		b.box(0, -h + 0.06f, 0.65f, w - 0.1f, 0.05f, 0.6f, {0.025f, 0.022f, 0.02f});
		for (const float s : {-1.0f, 1.0f}) { for (int k = 0; k < 4; ++k) { b.box(s * (w - 0.1f), -h * 0.15f, 0.26f + 0.29f * f(k), 0.13f, h * 0.85f, 0.14f, stone * d(0.85f, 1.15f), 0.06f); } }
		b.box(0, -h * 0.1f, 1.36f, w + 0.13f, h * 0.95f, 0.09f, oak * 1.7f);
		b.box(0, -h * 0.35f, 2.15f, w * 0.8f, h * 0.62f, 0.72f, stone * 1.05f);
		for (int k = 0; k < 4; ++k) { const float a = -w * 0.45f + w * 0.3f * f(k); b.rod(b.at(a, -h * 0.5f, 0.17f), b.at(a + d(-0.1f, 0.1f), h * 0.35f, 0.2f), 0.05f, oak * 0.7f); }
		for (int k = 0; k < 7; ++k) { g.lump(d(-w * 0.5f, w * 0.5f), d(-h * 0.4f, h * 0.2f), d(0.24f, 0.4f), {0.08f, 0.08f, d(0.1f, 0.22f)}, k % 2 ? flame : ember, 1.1f); }
		b.rod(b.at(0, -h * 0.1f, 1.28f), b.at(0, -h * 0.1f, 0.84f), 0.012f, iron, 4); limb(to.walls, b.at(0, -h * 0.1f, 0.58f), b.at(0, -h * 0.1f, 0.84f), 0.14f, 0.17f, 9, iron);
		for (int k = 0; k < 3; ++k) { const float a = (f(k) - 1) * w * 0.6f; b.rod(b.at(a, h * 0.4f, 1.45f), b.at(a, h * 0.4f, 1.45f + d(0.12f, 0.24f)), d(0.04f, 0.07f), V3{0.35f, 0.2f, 0.12f} * d(0.7f, 1.3f), 8); }
		break;
	}
	case K::Oven:
		b.box(0, 0, 0.35f, w, h, 0.35f, stone); blob(to.walls, d, b.at(0, -0.05f, 0.7f), V3{w * 0.95f, h * 0.95f, 0.75f}, 6, 12, V3{0.36f, 0.2f, 0.13f}, 0.03f);
		b.box(0, h * 0.82f, 0.94f, 0.3f, 0.06f, 0.24f, {0.02f, 0.018f, 0.016f}); g.lump(0, h * 0.88f, 0.84f, {0.2f, 0.04f, 0.1f}, ember, 1.2f);
		b.box(0, h * 0.86f, 1.21f, 0.38f, 0.08f, 0.06f, stone * 1.2f); b.rod(b.at(0, -h * 0.5f, 1.3f), b.at(0, -h * 0.5f, 2.95f), 0.16f, stone * 0.8f, 8);
		break;
	case K::Shelf:
		b.box(0, -h + 0.02f, 0.9f, w, 0.02f, 0.9f, deal * 0.7f);
		for (const float s : {-1.0f, 1.0f}) { b.box(s * (w - 0.025f), 0, 0.9f, 0.025f, h, 0.9f, oak * 1.9f); }
		for (int k = 0; k < 5; ++k)
		{
			const float up = 0.08f + 0.42f * f(k);
			b.box(0, 0, up, w, h, 0.018f, deal);
			if (k == 4) { continue; }
			for (float a = -w + 0.12f; a < w - 0.1f;)
			{
				const float luck = d();
				if (luck < 0.35f) { const float r = d(0.05f, 0.085f), t = d(0.12f, 0.26f); limb(to.walls, b.at(a + r, 0, up), b.at(a + r, 0, up + t), r, r * d(0.6f, 0.95f), 7, V3{0.36f, 0.22f, 0.13f} * d(0.7f, 1.4f)); a += r * 2 + 0.03f; }
				else if (luck < 0.65f) { const int books = 2 + static_cast<int>(d() * 4); for (int q = 0; q < books && a < w - 0.06f; ++q) { const float t = d(0.018f, 0.032f); b.box(a + t, -0.02f, up + 0.12f, t, 0.09f, d(0.09f, 0.115f), dyes[d.next() % 6]); a += t * 2 + 0.004f; } }
				else if (luck < 0.85f) { b.box(a + 0.1f, 0, up + 0.08f, 0.09f, std::min(0.11f, h * 0.8f), 0.07f, deal * d(0.7f, 1.2f)); a += 0.23f; }
				else { a += d(0.08f, 0.2f); }
			}
		}
		break;
	case K::Counter:
		b.box(0, 0, 0.765f, w + 0.04f, h + 0.04f, 0.035f, deal * 1.1f);
		for (float a = -w + 0.1f; a < w; a += 0.2f) { b.box(a, h - 0.05f, 0.37f, 0.095f, 0.025f, 0.36f, oak * d(1.5f, 1.9f)); }
		b.box(0, -h + 0.06f, 0.37f, w - 0.02f, 0.02f, 0.36f, oak * 1.3f); for (const float s : {-1.0f, 1.0f}) { b.box(s * (w - 0.03f), 0, 0.37f, 0.03f, h - 0.04f, 0.37f, oak * 1.7f); }
		break;
	case K::Anvil:
	{
		// The anvil on its stump at one end, and the forge with its coals beside it.
		const float a = w > 0.45f ? w * 0.42f : 0;
		limb(to.walls, b.at(a, 0, 0), b.at(a, 0, 0.5f), 0.25f, 0.23f, 9, oak * 1.6f);
		b.box(a, 0, 0.54f, 0.15f, 0.11f, 0.04f, iron); b.box(a, 0, 0.62f, 0.07f, 0.06f, 0.05f, iron); b.box(a, 0, 0.735f, 0.2f, 0.085f, 0.065f, iron * 1.1f, 0.01f);
		limb(to.walls, b.at(a + 0.19f, 0, 0.755f), b.at(a + 0.42f, 0, 0.775f), 0.065f, 0.012f, 7, iron * 1.1f);
		g.box(a - 0.03f, 0, 0.81f, 0.17f, 0.014f, 0.012f, ember * 1.1f);  // the iron being worked
		if (a > 0)
		{
			for (int k = 0; k < 3; ++k) { b.box(-w * 0.5f, 0, 0.12f + 0.2f * f(k), w * 0.48f, h * 0.95f, 0.1f, stone * d(0.38f, 0.55f), 0.05f); }
			// A rim about the bed of coals, which is brightest in the middle.
			for (const float s : {-1.0f, 1.0f}) { b.box(-w * 0.5f, s * h * 0.87f, 0.67f, w * 0.48f, h * 0.08f, 0.06f, stone * 0.5f, 0.05f); b.box(-w * 0.5f + s * w * 0.43f, 0, 0.67f, w * 0.05f, h * 0.8f, 0.06f, stone * 0.5f, 0.05f); }
			b.box(-w * 0.5f, 0, 0.625f, w * 0.4f, h * 0.8f, 0.01f, {0.03f, 0.026f, 0.024f});
			for (int k = 0; k < 46; ++k)
			{
				const float p = d(-0.36f, 0.36f), q = d(-0.72f, 0.72f), r = d(0.025f, 0.045f);
				if (std::hypot(p * 2, q) > d(0.25f, 0.7f)) { b.lump(-w * 0.5f + p * w, q * h, 0.645f, {r, r, r * 0.8f}, {0.03f, 0.027f, 0.025f}); } else { g.lump(-w * 0.5f + p * w, q * h, 0.65f, {r, r, r * 0.8f}, ember, 1.1f); }
			}
		}
		break;
	}
	case K::Loom:
		for (const float s : {-1.0f, 1.0f}) { b.box(s * (w - 0.05f), -h * 0.3f, 0.85f, 0.045f, 0.05f, 0.85f, oak * 1.8f); b.box(s * (w - 0.05f), 0, 0.4f, 0.04f, h, 0.05f, oak * 1.8f); b.box(s * (w - 0.05f), h - 0.06f, 0.4f, 0.045f, 0.05f, 0.4f, oak * 1.8f); }
		b.rod(b.at(-w, -h * 0.3f, 1.62f), b.at(w, -h * 0.3f, 1.62f), 0.05f, deal, 7); b.rod(b.at(-w, h - 0.06f, 0.78f), b.at(w, h - 0.06f, 0.78f), 0.055f, deal, 7); b.box(0, 0, 1.15f, w - 0.1f, 0.02f, 0.05f, deal * 1.3f);
		for (int k = 0; k < 18; ++k) { const float a = -w + 0.14f + (w - 0.14f) * 2 * f(k) / 17; b.rod(b.at(a, -h * 0.3f, 1.58f), b.at(a, h - 0.06f, 0.84f), 0.004f, linen * 1.2f, 3); }
		{ const V3 wool = dyes[d.next() % 6], out = unit(V3{0, 0.7f, 0.8f}); for (const float s : {1.0f, -1.0f}) { quad(to.walls, b.at(-w + 0.13f, h - 0.05f, 0.845f), b.at(w - 0.13f, h - 0.05f, 0.845f), b.at(w - 0.13f, h * 0.35f, 1.14f), b.at(-w + 0.13f, h * 0.35f, 1.14f), out * s, wool); } }
		break;
	case K::Pew:
		b.box(0, 0.02f, 0.42f, w, h * 0.9f, 0.025f, deal * 0.8f); b.box(0, -h + 0.04f, 0.68f, w, 0.025f, 0.24f, deal * 0.75f);
		for (const float s : {-1.0f, 1.0f}) { b.box(s * (w - 0.03f), 0, 0.3f, 0.03f, h, 0.3f, oak * 1.6f); b.box(s * (w - 0.03f), -h + 0.05f, 0.72f, 0.035f, 0.05f, 0.3f, oak * 1.6f); }
		break;
	case K::Altar:
		b.box(0, 0, 0.1f, w + 0.1f, h + 0.1f, 0.1f, stone); b.box(0, 0, 0.45f, w - 0.06f, h - 0.06f, 0.27f, stone * 1.3f); b.box(0, 0, 0.765f, w + 0.02f, h + 0.02f, 0.045f, stone * 1.6f);
		b.box(0, 0, 0.815f, w * 0.45f, h + 0.03f, 0.006f, dyes[1] * 1.3f); b.box(0, h + 0.035f, 0.6f, w * 0.45f, 0.006f, 0.21f, dyes[1] * 1.3f);
		for (int k = 0; k < 6; ++k) { const float a = (k < 3 ? -1.0f : 1.0f) * w * (0.58f + 0.16f * f(k % 3)), t = 0.12f + 0.09f * f((k * 2) % 3); b.rod(b.at(a, 0, 0.81f), b.at(a, 0, 0.81f + t), 0.025f, linen * 1.3f, 6); g.lump(a, 0, 0.85f + t, {0.016f, 0.016f, 0.045f}, flame, 1.3f); }
		break;
	case K::Chest:
		b.box(0, 0, 0.23f, w, h, 0.23f, deal * 0.7f); { const V3 mid = b.at(0, 0, 0.46f); limb(to.walls, mid - V3{w, 0, 0}, mid + V3{w, 0, 0}, h * 0.96f, h * 0.96f, 10, deal * 0.8f); }
		for (const float s : {-0.6f, 0.6f}) { b.box(s * w, 0, 0.23f, 0.03f, h + 0.012f, 0.24f, iron * 1.5f); } b.box(0, h + 0.01f, 0.42f, 0.05f, 0.015f, 0.07f, V3{0.4f, 0.28f, 0.08f});
		break;
	case K::Workbench:
		b.box(0, 0, 0.74f, w, h, 0.06f, deal); b.legs(w - 0.1f, h - 0.1f, 0.7f, 0.06f, oak * 1.7f); b.box(0, 0, 0.22f, w - 0.1f, h - 0.1f, 0.02f, deal * 0.8f);
		b.box(w - 0.12f, h * 0.3f, 0.86f, 0.05f, 0.1f, 0.07f, oak * 2); b.rod(b.at(-w * 0.3f, -h * 0.4f, 0.83f), b.at(w * 0.05f, -h * 0.15f, 0.83f), 0.016f, deal * 1.4f); b.box(-w * 0.33f, -h * 0.42f, 0.84f, 0.035f, 0.06f, 0.03f, iron * 2);
		for (int k = 0; k < 4; ++k) { b.box(-w * 0.4f + 0.14f * f(k), 0.02f, 0.28f + 0.05f * f(k % 2), 0.3f, 0.06f, 0.025f, deal * d(0.9f, 1.3f)); }
		for (int k = 0; k < 9; ++k) { b.lump(d(-w * 0.8f, w * 0.8f), d(-h * 0.7f, h * 0.8f), 0.803f, {0.035f, 0.012f, 0.008f}, deal * 1.9f); }
		break;
	case K::Millstone:
		for (int k = 0; k < 2; ++k) { const float r = std::min(w, h) * (k ? 0.92f : 1.0f); limb(to.walls, b.at(0, 0, 0.28f + 0.26f * f(k)), b.at(0, 0, 0.52f + 0.26f * f(k)), r, r, 18, stone * (k ? 1.25f : 1.0f)); const V3 up{0, 0, 1}; const float top = 0.52f + 0.26f * f(k); for (int q = 0; q < 18; ++q) { const float a0 = Tau * f(q) / 18, a1 = Tau * f(q + 1) / 18; const int32_t i = put(to.walls, b.at(0, 0, top), up, stone * 1.1f), j = put(to.walls, b.at(0, 0, top) + round(a0, r), up, stone * 1.4f), l = put(to.walls, b.at(0, 0, top) + round(a1, r), up, stone * 1.4f); face(to.walls, i, j, l); } }
		b.box(0, 0, 0.14f, w, h, 0.14f, oak * 1.8f); b.rod(b.at(0, 0, 0.6f), b.at(0, 0, 2.9f), 0.06f, oak * 2, 6); limb(to.walls, b.at(0, 0, 1.05f), b.at(0, 0, 1.45f), 0.1f, 0.34f, 4, deal);
		break;
	default: break;
	}
	return to;
}

std::vector<V3> lampsOf(const Place& place)
{
	std::vector<V3> out;
	for (size_t r = 0; r < place.rooms.size(); ++r)
	{
		const Room& q = place.rooms[r];
		bool lit = q.w * q.h < 7;
		for (const Furn& piece : place.furniture) { lit |= static_cast<size_t>(piece.room) == r && (piece.kind == FurnKind::Hearth || piece.kind == FurnKind::Oven) && q.w * q.h < 60; }
		if (lit) { continue; }
		const int nx = std::clamp(static_cast<int>(q.w / 6.5f + 0.5f), 1, 3), ny = std::clamp(static_cast<int>(q.h / 6.5f + 0.5f), 1, 3);
		for (int i = 0; i < nx; ++i) { for (int j = 0; j < ny; ++j) { out.push_back({q.x + q.w * (f(i) + 0.5f) / f(nx), q.y + q.h * (f(j) + 0.5f) / f(ny), f(q.floor) * Storey + 2.25f}); } }
	}
	return out;
}

void hangLamp(Work& to, V3 at)
{
	Dice d(static_cast<uint32_t>(at.x * 31 + at.y * 17));
	limb(to.walls, at + V3{0, 0, 0.14f}, {at.x, at.y, at.z + 0.72f}, 0.01f, 0.01f, 3, iron);
	limb(to.walls, at + V3{0, 0, 0.1f}, at + V3{0, 0, 0.17f}, 0.12f, 0.03f, 6, iron); limb(to.walls, at - V3{0, 0, 0.14f}, at - V3{0, 0, 0.11f}, 0.09f, 0.1f, 6, iron);
	for (int k = 0; k < 4; ++k) { const float a = Tau * (f(k) + 0.5f) / 4; limb(to.walls, at + round(a, 0.085f, -0.12f), at + round(a, 0.09f, 0.11f), 0.007f, 0.007f, 3, iron); }
	blob(to.glow, d, at, {0.055f, 0.055f, 0.09f}, 4, 6, flame, 0.03f, 1.1f);
}
}  // namespace hz::masonry
