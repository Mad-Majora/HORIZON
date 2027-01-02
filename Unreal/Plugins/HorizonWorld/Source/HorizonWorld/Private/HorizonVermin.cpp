#include "HorizonVermin.h"

#include <cmath>

namespace hz::vermin
{
using figure::Joint;
using figure::Lump;
using figure::Mesh;
using figure::V3;

Mesh shape(Part part)
{
	using L = std::vector<Lump>;
	const V3 fur{0.075f, 0.058f, 0.046f}, bare{0.22f, 0.12f, 0.1f}, hide{0.05f, 0.04f, 0.045f}, soot{0.045f, 0.035f, 0.035f}, red{2.4f, 0.25f, 0.08f}, ember{2.4f, 0.8f, 0.2f};
	switch (part)
	{
	case Part::Rat:
	{
		L b{{{-8, 0, 6}, {1, 0, 6.5f}, 5.8f, 4.8f, 1, 1, fur}, {{2, 0, 6.5f}, {10, 0, 6}, 4.2f, 2.8f, 1, 1, fur * 1.15f}, {{10, 0, 6}, {15, 0, 4.6f}, 2.8f, 1.1f, 1, 1, fur * 1.3f}, {{-12, 0, 5}, {-22, 3, 2.2f}, 1.4f, 0.9f, 1, 1, bare}, {{-22, 3, 2.2f}, {-36, -3, 1.4f}, 0.9f, 0.5f, 1, 1, bare}};
		for (const float s : {-1.0f, 1.0f})
		{
			b.push_back({{7.5f, s * 2.6f, 9.6f}, {7, s * 3.4f, 11}, 1.5f, 1.7f, 1, 0.8f, bare});
			b.push_back({{11.2f, s * 2.1f, 7.2f}, {11.4f, s * 2.1f, 7.2f}, 0.6f, 0.6f, 1, 1, ember});
			b.push_back({{3, s * 3, 4}, {5, s * 3.4f, 0.6f}, 1.3f, 0.9f, 1, 1, bare}); b.push_back({{-7, s * 4, 4}, {-4, s * 4.6f, 0.6f}, 2, 1, 1, 1, bare});
		}
		return figure::sculpt(b, 0.9f, 1.2f);
	}
	case Part::Bat:
		return figure::sculpt(L{{{-5, 0, 0}, {3, 0, 0}, 3, 3.4f, 1, 1, soot}, {{4, 0, 1}, {7, 0, 1}, 2.8f, 2, 1, 1, soot * 1.5f}, {{5, -2, 3}, {5, -3, 7}, 1.3f, 0.5f, 1, 1, soot}, {{5, 2, 3}, {5, 3, 7}, 1.3f, 0.5f, 1, 1, soot}, {{7.6f, -1.2f, 1.8f}, {7.7f, -1.2f, 1.8f}, 0.5f, 0.5f, 1, 1, ember}, {{7.6f, 1.2f, 1.8f}, {7.7f, 1.2f, 1.8f}, 0.5f, 0.5f, 1, 1, ember}}, 0.9f, 1);
	case Part::Wing:  // three long fingers with skin between
	{
		L b{{{1, 0, 0}, {5, 11, 1}, 0.9f, 0.7f, 1, 1, soot * 2}};
		for (int i = 0; i < 4; ++i) { const float t = static_cast<float>(i); b.push_back({{3 - t, 6 - t, 0.5f}, {4 - 7 * t, 31 - 5.5f * t, 0}, 3.6f, 1.6f, 1.3f, 0.22f, soot * (1.1f + 0.15f * t)}); }
		return figure::sculpt(b, 0.9f, 1);
	}
	case Part::Spider:
	{
		L b{{{-44, 0, 50}, {-20, 0, 50}, 22, 24, 1.05f, 0.95f, hide}, {{-4, 0, 43}, {16, 0, 42}, 14, 13, 1.1f, 0.85f, hide * 1.35f}, {{-40, 0, 66}, {-24, 0, 70}, 6, 7, 1.6f, 0.6f, {0.14f, 0.045f, 0.035f}}};
		for (const float s : {-1.0f, 1.0f})
		{
			b.push_back({{25, s * 5, 40}, {33, s * 5.5f, 33}, 3.8f, 2.8f, 1, 1, hide * 1.8f}); b.push_back({{33, s * 5.5f, 33}, {31, s * 4, 24}, 2, 0.5f, 1, 1, {0.02f, 0.015f, 0.015f}});
			for (int e = 0; e < 3; ++e) { const float t = static_cast<float>(e); b.push_back({{27 - 3 * t, s * (2.5f + 3.2f * t), 48 + 1.5f * t}, {27.3f - 3 * t, s * (2.5f + 3.2f * t), 48 + 1.5f * t}, 1.5f - 0.2f * t, 1.5f - 0.2f * t, 1, 1, red}); }
		}
		return figure::sculpt(b, 2.2f, 4);
	}
	case Part::Leg:
		return figure::sculpt(L{{{0, 0, 0}, {0, 42, 34}, 4, 3, 1, 1, hide * 1.5f}, {{0, 42, 34}, {0, 82, -40}, 3, 1.1f, 1, 1, hide * 1.1f}, {{0, 20, 17}, {0, 30, 25}, 4.2f, 4, 1, 1, {0.11f, 0.05f, 0.04f}}}, 1.7f, 1.5f);
	default: return {};
	}
}

Joint leg(int which, float stride, float pace, float ready, float swipe)
{
	const int row = which % 4;
	const float side = which < 4 ? -1.0f : 1.0f, out = -46 + 34 * static_cast<float>(row);  // the front pair reach forward
	// Every other leg is off the ground at once.
	const float turn = 6.28318f * (stride + ((row + (which < 4 ? 0 : 1)) % 2 ? 0.5f : 0.0f)), lift = pace * 16 * std::fmax(0.0f, std::cos(turn)), sweep = pace * 17 * std::sin(turn);
	const float high = row == 0 ? 62 * ready + 18 * swipe : 0;
	// Out to the side, turned forward or back, and then lifted at the hip.
	const Joint hip = Joint::make({10 - 7 * static_cast<float>(row), side * 9, 40}, 0, 0, side * out - side * sweep);
	Joint raised = hip * Joint::make({}, 0, side * (lift + high), 0);
	if (side < 0) { raised.y = raised.y * -1; raised.x = raised.x * -1; }
	return raised;
}

Joint wing(int side, float beat)
{
	const float s = side ? 1.0f : -1.0f;
	Joint w = Joint::make({1, s * 2, 1}, 0, -s * (42 * std::sin(beat * 6.28318f) + 6), 0);
	if (side == 0) { w.y = w.y * -1; w.x = w.x * 1; w.z = w.z * 1; }
	return w;
}
}  // namespace hz::vermin
