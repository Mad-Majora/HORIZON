#include "HorizonLabour.h"

#include <algorithm>
#include <cmath>

#include "HorizonClay.h"
#include "horizon/town.h"

namespace hz::labour
{
namespace
{
using namespace clay;
using F = FurnKind;
using M = Move;
using T = Tool;
using D = Dust;
constexpr FurnKind Out = FurnKind::Count;
constexpr float Street = -0.15f;
float f(int v) { return static_cast<float>(v); }
/** A block without moss on it. */
void plank(Mesh& m, Dice& d, V3 middle, V3 half, V3 colour, float worn) { block(m, d, middle, half, 0, colour, worn, {0, 0, 1}, 0); }
}

const std::vector<Step>& craft(BizKind trade)
{
	static const std::vector<Step> Trades[kBizKinds] = {
		/* Farm */ {{"turn the soil", "the next row", Out, M::Strike, 4, 1.3f, T::Spade, D::Earth}, {"water it", "the next row", Out, M::Hold, 2, 1.8f, T::Ladle, D::Water}, {"chop out the weeds", "the next row", Out, M::Strike, 5, 1.0f, T::Spade, D::Earth}},
		/* Pasture */ {{"cut the long grass", "the long grass", Out, M::Strike, 5, 1.1f, T::Knife, D::Earth}, {"drive in a fence post", "the fence", Out, M::Strike, 4, 1.2f, T::Hammer, D::Chips}, {"fill the trough", "the trough", Out, M::Hold, 2, 2.0f, T::Ladle, D::Water}},
		/* Mill */ {{"heave up a sack of grain", "the barrels", F::Barrel, M::Carry, 1, 1, T::Sack, D::None}, {"pour it in, not too fast", "the millstone", F::Millstone, M::Hold, 3, 1.9f, T::Sack, D::Flour}, {"sift the flour", "the bench", F::Workbench, M::Strike, 5, 0.9f, T::None, D::Flour}, {"put the flour away", "the chest", F::Chest, M::Carry, 1, 1, T::Sack, D::None}},
		/* Bakery */ {{"fetch flour", "the barrels", F::Barrel, M::Carry, 1, 1, T::Sack, D::None}, {"knead the dough", "the bench", F::Workbench, M::Strike, 6, 1.0f, T::None, D::Flour}, {"bake it until it is brown", "the oven", F::Oven, M::Hold, 2, 2.6f, T::None, D::Sparks}, {"set the loaves out", "the counter", F::Counter, M::Carry, 1, 1, T::None, D::None}},
		/* Butcher */ {{"lift out a side of meat", "the barrels", F::Barrel, M::Carry, 1, 1, T::Sack, D::None}, {"cut it into joints", "the block", F::Workbench, M::Strike, 5, 1.1f, T::Knife, D::Chips}, {"salt the rest", "the barrels", F::Barrel, M::Hold, 2, 1.5f, T::None, D::Flour}, {"lay out the good cuts", "the counter", F::Counter, M::Carry, 1, 1, T::None, D::None}},
		/* Fishery */ {{"let the line out", "the water's edge", Out, M::Hold, 2, 2.4f, T::None, D::Water}, {"haul the net in", "the water's edge", Out, M::Strike, 5, 1.2f, T::None, D::Water}},
		/* Tavern */ {{"draw a mug, without the froth", "the barrels", F::Barrel, M::Hold, 2, 1.6f, T::Ladle, D::Water}, {"bring it over", "a table", F::Table, M::Carry, 1, 1, T::Ladle, D::None}, {"stir the pot", "the hearth", F::Hearth, M::Strike, 4, 1.2f, T::Ladle, D::Sparks}, {"wipe the counter down", "the counter", F::Counter, M::Strike, 4, 0.9f, T::None, D::Glint}},
		/* Woodcutter */ {{"swing at the trunk", "a tree", Out, M::Strike, 6, 1.2f, T::Axe, D::Chips}, {"saw a log through", "a tree", Out, M::Hold, 3, 1.7f, T::None, D::Chips}},
		/* Smithy */ {{"pick out a bar of iron", "the barrels", F::Barrel, M::Carry, 1, 1, T::None, D::None}, {"bring it to a red heat", "the forge", F::Anvil, M::Hold, 2, 2.4f, T::None, D::Sparks}, {"hammer it into shape", "the anvil", F::Anvil, M::Strike, 7, 1.0f, T::Hammer, D::Sparks}, {"quench it", "the barrels", F::Barrel, M::Hold, 1, 1.4f, T::None, D::Water}, {"hang it up", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}},
		/* Mine */ {{"fetch the lamp oil", "the barrels", F::Barrel, M::Carry, 1, 1, T::None, D::None}, {"break the ore", "the bench", F::Workbench, M::Strike, 6, 1.1f, T::Hammer, D::Sparks}, {"wash the grit out", "the barrels", F::Barrel, M::Hold, 2, 1.8f, T::Ladle, D::Water}, {"weigh what is left", "the chest", F::Chest, M::Carry, 1, 1, T::Sack, D::None}},
		/* Weaver */ {{"choose the yarn", "the chest", F::Chest, M::Carry, 1, 1, T::Sack, D::None}, {"throw the shuttle", "the loom", F::Loom, M::Strike, 7, 0.9f, T::None, D::Glint}, {"let the dye take", "the vat", F::Barrel, M::Hold, 2, 2.2f, T::Ladle, D::Water}, {"fold it away", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}},
		/* Tailor */ {{"take down a bolt of cloth", "the shelf", F::Shelf, M::Carry, 1, 1, T::Sack, D::None}, {"cut along the chalk", "the bench", F::Workbench, M::Hold, 3, 1.5f, T::Knife, D::Glint}, {"sew the seam", "the bench", F::Workbench, M::Strike, 7, 0.85f, T::None, D::Glint}, {"lay it out to be seen", "the counter", F::Counter, M::Carry, 1, 1, T::None, D::None}},
		/* Carpenter */ {{"pull out a straight board", "the barrels", F::Barrel, M::Carry, 1, 1, T::None, D::None}, {"saw it to the line", "the bench", F::Workbench, M::Hold, 3, 1.6f, T::None, D::Chips}, {"drive the pegs in", "the bench", F::Workbench, M::Strike, 5, 1.0f, T::Hammer, D::Chips}, {"stand it with the others", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}},
		/* Apothecary */ {{"take down the right jars", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}, {"grind the roots", "the bench", F::Workbench, M::Strike, 6, 0.95f, T::None, D::Earth}, {"let it steep, and no longer", "the bench", F::Workbench, M::Hold, 2, 2.4f, T::Ladle, D::Water}, {"cork it and label it", "the counter", F::Counter, M::Carry, 1, 1, T::None, D::None}},
		/* Store */ {{"fetch more from the back", "the barrels", F::Barrel, M::Carry, 1, 1, T::Sack, D::None}, {"weigh it out fairly", "the counter", F::Counter, M::Hold, 3, 1.7f, T::None, D::Flour}, {"stack the shelf", "the shelf", F::Shelf, M::Carry, 1, 1, T::Sack, D::None}, {"add up the book", "the desk", F::Desk, M::Strike, 4, 1.1f, T::None, D::None}},
		/* Builder */ {{"mix the mortar", "the barrels", F::Barrel, M::Hold, 2, 2.0f, T::Spade, D::Earth}, {"square a stone", "the bench", F::Workbench, M::Strike, 6, 1.05f, T::Hammer, D::Chips}, {"pack it for the cart", "the chest", F::Chest, M::Carry, 1, 1, T::Sack, D::None}},
		/* Temple */ {{"trim the lamps", "the altar", F::Altar, M::Hold, 2, 2.0f, T::None, D::Glint}, {"sweep between the benches", "the benches", F::Pew, M::Strike, 5, 1.1f, T::Broom, D::Earth}, {"put the books in order", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}},
		/* Watch */ {{"write up the night", "the desk", F::Desk, M::Hold, 2, 1.9f, T::None, D::None}, {"put an edge on the blades", "the barrels", F::Barrel, M::Strike, 6, 1.0f, T::Knife, D::Sparks}, {"count the keys", "the chest", F::Chest, M::Carry, 1, 1, T::None, D::None}},
		/* Hall */ {{"copy out a letter", "a desk", F::Desk, M::Hold, 3, 1.8f, T::None, D::None}, {"press the seals", "the table", F::Table, M::Strike, 4, 1.2f, T::Hammer, D::Glint}, {"file it where it can be found", "the shelf", F::Shelf, M::Carry, 1, 1, T::None, D::None}},
		/* School */ {{"fetch the books", "the shelf", F::Shelf, M::Carry, 1, 1, T::Sack, D::None}, {"go over the lesson", "the desk", F::Desk, M::Hold, 2, 2.0f, T::None, D::None}, {"clap out the rhyme", "a table", F::Table, M::Strike, 6, 1.0f, T::None, D::None}},
	};
	return Trades[std::clamp(static_cast<int>(trade), 0, kBizKinds - 1)];
}

std::vector<Spot> spots(const Town& town, Id workplace, BizKind trade, const Step& step)
{
	std::vector<Spot> all;
	if (workplace < 0 || workplace >= static_cast<Id>(town.places().size())) { return all; }
	const Place& p = town.places()[static_cast<size_t>(workplace)];
	if (step.at != Out)
	{
		for (const Furn& q : p.furniture)
		{
			if (q.kind != step.at) { continue; }
			const float floor = f(p.rooms[static_cast<size_t>(q.room)].floor) * 3.0f, high = q.kind == F::Shelf ? 1.2f : q.kind == F::Pew ? 0.45f : 0.8f;
			all.push_back({{q.x + q.w / 2, q.y + q.h / 2, floor + high}, {q.x, q.y, floor}, {q.x + q.w, q.y + q.h, floor + high}});
		}
		return all;
	}
	// Out of doors: a patch of whatever they work with.
	const TownMap& map = town.map();
	const bool wood = trade == BizKind::Woodcutter, fish = trade == BizKind::Fishery;
	const int rim = !p.outdoor ? 4 : wood || fish ? 1 : 0;  // some work in the yard round the house
	for (int pass = 0; pass < 2 && all.empty(); ++pass)
	{
		for (int y = p.ty - rim; y < p.ty + p.th + rim; ++y)
		{
			for (int x = p.tx - rim; x < p.tx + p.tw + rim; ++x)
			{
				const Tile t = map.at(x, y);
				auto wet = [&](int a, int b) { return a >= 0 && b >= 0 && a < map.w && b < map.h && map.at(a, b) == Tile::Water; };
				bool good = t == Tile::Crop || t == Tile::Pasture || t == Tile::Grass;
				if (wood) { good = t == Tile::Tree; }
				else if (fish) { good = t != Tile::Water && t != Tile::Building && t != Tile::Wall && t != Tile::Tree && (wet(x + 1, y) || wet(x - 1, y) || wet(x, y + 1) || wet(x, y - 1)); }
				else if (trade == BizKind::Farm) { good = t == Tile::Crop || (pass == 1 && t != Tile::Water && t != Tile::Building && t != Tile::Wall); }  // some fields lie fallow
				if (!good) { continue; }
				const float r = wood ? 0.45f : 0.5f, high = wood ? 1.1f : 0.0f, cx = (f(x) + 0.5f) * kTile, cy = (f(y) + 0.5f) * kTile;
				all.push_back({{cx, cy, Street + high}, {cx - r, cy - r, Street}, {cx + r, cy + r, Street + high}});
			}
		}
	}
	return all;
}

void Bout::begin(const Step& what, float skilled)
{
	*this = Bout();
	step = what;
	skill = std::clamp(skilled, 0.0f, 100.0f);
	going = true;
}

float Bout::low() const { return step.move != Move::Hold ? 0.5f - (0.075f + 0.0007f * skill) : 0.8f - (0.08f + 0.0006f * skill); }
float Bout::high() const { return step.move != Move::Hold ? 0.5f + (0.075f + 0.0007f * skill) : 0.8f + (0.08f + 0.0006f * skill); }

float Bout::mark() const
{
	if (step.move == Move::Hold) { return held ? std::min(1.0f, clock / step.pace) : 0; }
	if (step.move == Move::Carry) { return 0.5f; }
	// Back and forth, a little quicker with every stroke.
	const float t = std::fmod(clock * (1 + 0.06f * f(done)) / step.pace, 2.0f);
	return t < 1 ? t : 2 - t;
}

bool Bout::land(float where)
{
	const float off = std::max(0.0f, std::max(low() - where, where - high()));
	last = std::clamp(1 - off / 0.3f, 0.0f, 1.0f);
	total += last;
	++done;
	held = false;
	clock = 0;
	return true;
}

bool Bout::tick(float seconds)
{
	if (!going || over()) { return false; }
	if (step.move == Move::Hold)
	{
		if (!held) { return false; }
		clock += seconds;
		return clock >= step.pace && land(1.4f);  // spoiled
	}
	clock += seconds;
	return false;
}

bool Bout::press()
{
	if (!going || over()) { return false; }
	if (step.move == Move::Hold) { if (!held) { held = true; clock = 0; } return false; }
	return land(mark());
}

bool Bout::release() { return going && !over() && step.move == Move::Hold && held && land(mark()); }

Mesh shape(Tool tool)
{
	Mesh m;
	Dice d(static_cast<uint32_t>(tool) + 3);
	const V3 wood{0.2f, 0.11f, 0.05f}, iron{0.13f, 0.13f, 0.14f}, edge{0.42f, 0.43f, 0.45f}, sack{0.32f, 0.25f, 0.15f};
	switch (tool)
	{
	case Tool::Hammer:
		limb(m, {0, 0, -0.08f}, {0, 0, 0.3f}, 0.016f, 0.014f, 7, wood);
		plank(m, d, {0.01f, 0, 0.31f}, {0.06f, 0.026f, 0.026f}, iron, 0.03f);
		break;
	case Tool::Knife:
		limb(m, {0, 0, -0.06f}, {0, 0, 0.06f}, 0.015f, 0.013f, 7, wood);
		for (const float s : {1.0f, -1.0f}) { quad(m, {-0.012f, 0, 0.06f}, {0.028f, 0, 0.07f}, {0.018f, 0, 0.24f}, {-0.012f, 0, 0.29f}, {0, s, 0}, edge); }
		plank(m, d, {0.003f, 0, 0.16f}, {0.012f, 0.004f, 0.1f}, edge, 0);
		break;
	case Tool::Spade:
		limb(m, {0, 0, -0.35f}, {0, 0, 0.62f}, 0.017f, 0.017f, 7, wood);
		plank(m, d, {0.01f, 0, 0.74f}, {0.01f, 0.09f, 0.14f}, iron * 1.5f, 0.02f);
		break;
	case Tool::Axe:
		limb(m, {0, 0, -0.25f}, {0.02f, 0, 0.48f}, 0.018f, 0.016f, 7, wood);
		plank(m, d, {0.02f, 0, 0.47f}, {0.04f, 0.02f, 0.035f}, iron, 0.02f);
		for (const float s : {1.0f, -1.0f}) { quad(m, {0.05f, s * 0.018f, 0.44f}, {0.14f, 0, 0.39f}, {0.14f, 0, 0.56f}, {0.05f, s * 0.018f, 0.505f}, unit({0.2f, s, 0}), edge); }
		break;
	case Tool::Broom:
		limb(m, {0, 0, -0.35f}, {0, 0, 0.6f}, 0.014f, 0.014f, 7, wood);
		for (int k = 0; k < 16; ++k) { const float a = Tau * f(k) / 16; limb(m, V3{0, 0, 0.56f} + round(a, 0.015f), V3{0, 0, 0.86f} + round(a, d(0.05f, 0.09f)), 0.01f, 0.005f, 3, {0.4f, 0.28f, 0.1f}); }
		break;
	case Tool::Ladle:
		limb(m, {0, 0, -0.1f}, {0, 0, 0.26f}, 0.01f, 0.009f, 6, wood);
		limb(m, {0.03f, 0, 0.25f}, {0.03f, 0, 0.32f}, 0.035f, 0.05f, 9, wood * 1.3f);
		break;
	case Tool::Sack:
		blob(m, d, {0.08f, 0, 0.02f}, {0.17f, 0.22f, 0.16f}, 7, 11, sack, 0.07f, 1);
		limb(m, {0.08f, 0, 0.15f}, {0.08f, 0.01f, 0.23f}, 0.045f, 0.075f, 8, sack * 0.9f);
		break;
	default: break;
	}
	return m;
}
}
