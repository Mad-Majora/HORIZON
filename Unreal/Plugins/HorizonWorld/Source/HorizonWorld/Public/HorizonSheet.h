#pragma once

// A sheet of cloth as a grid of points joined by threads. Plain C++ with no Unreal in it, so it can be tested on its own.
// Units are centimetres and seconds. X runs along the top edge, Z is up.
#include <cmath>
#include <vector>

namespace hz
{
struct Vec3
{
	float x = 0, y = 0, z = 0;
	Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	Vec3 operator*(float k) const { return {x * k, y * k, z * k}; }
	float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
	Vec3 cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
	float length() const { return std::sqrt(dot(*this)); }
};

class Cloth  // no other type may be called this: two that share a full name also share their destructor, whichever the linker picks
{
public:
	int cols = 0, rows = 0;  // points across and down
	std::vector<Vec3> at;
	float wet = 0;           // 0 dry to 1 soaked

	/** Hangs from its whole top edge, starting at the origin. */
	void hang(int across, int down, float width, float height)
	{
		cols = across; rows = down;
		dx = width / static_cast<float>(cols - 1); dz = height / static_cast<float>(rows - 1);
		at.clear();
		for (int r = 0; r < rows; ++r) { for (int c = 0; c < cols; ++c) { at.push_back({dx * static_cast<float>(c), 0, -dz * static_cast<float>(r)}); } }
		before = at;
		left = 0;
	}

	/** Pushes the sheet out of an upright capsule, such as a person walking through it. */
	struct Body { Vec3 bottom; float height = 0, radius = 0; };

	void step(float seconds, const Vec3& wind, const Body* bodies = nullptr, int bodyCount = 0)
	{
		constexpr float tick = 1.0f / 90.0f;
		left += std::fmin(seconds, 0.1f);  // after a long pause, carry on rather than catch up
		while (left >= tick) { left -= tick; once(tick, wind, bodies, bodyCount); }
	}

	Vec3 normal(int c, int r) const
	{
		const Vec3 a = p(c > 0 ? c - 1 : c, r), b = p(c + 1 < cols ? c + 1 : c, r), u = p(c, r > 0 ? r - 1 : r), d = p(c, r + 1 < rows ? r + 1 : r);
		const Vec3 n = (b - a).cross(u - d);
		const float l = n.length();
		return l > 1e-4f ? n * (1.0f / l) : Vec3{0, -1, 0};
	}

private:
	std::vector<Vec3> before;
	float dx = 0, dz = 0, left = 0, clock = 0;

	const Vec3& p(int c, int r) const { return at[static_cast<size_t>(r * cols + c)]; }
	Vec3& p(int c, int r) { return at[static_cast<size_t>(r * cols + c)]; }

	void once(float dt, const Vec3& wind, const Body* bodies, int bodyCount)
	{
		// Wet cloth weighs more, so the same wind moves it less, and it swings for less time.
		clock = std::fmod(clock + dt, 1000.0f);
		const float catches = 0.008f / (1.0f + 1.6f * wet), keep = 0.992f - 0.012f * wet;
		for (int r = 1; r < rows; ++r)
		{
			for (int c = 0; c < cols; ++c)
			{
				const size_t i = static_cast<size_t>(r * cols + c);
				const Vec3 speed = (at[i] - before[i]) * (1.0f / dt), n = normal(c, r);
				// Swirls travel down the sheet, which is what makes a flag ripple.
				const float swirl = 1.0f + 0.45f * std::sin(clock * 7.0f - static_cast<float>(r) * 0.9f + static_cast<float>(c) * 0.5f);
				const float hit = (wind * swirl - speed).dot(n);
				Vec3 pull = n * (hit * std::fabs(hit) * catches);
				const float most = 6000.0f, strength = pull.length();
				if (strength > most) { pull = pull * (most / strength); }
				pull.z -= 981.0f;
				const Vec3 next = at[i] + (at[i] - before[i]) * keep + pull * (dt * dt);
				before[i] = at[i];
				at[i] = next;
			}
		}
		const float diagonal = std::sqrt(dx * dx + dz * dz);
		for (int pass = 0; pass < 12; ++pass)
		{
			for (int r = 0; r < rows; ++r)
			{
				for (int c = 0; c < cols; ++c)
				{
					if (c + 1 < cols) { tie(c, r, c + 1, r, dx, 1.0f); }
					if (r + 1 < rows) { tie(c, r, c, r + 1, dz, 1.0f); }
					if (c + 1 < cols && r + 1 < rows) { tie(c, r, c + 1, r + 1, diagonal, 0.3f); tie(c + 1, r, c, r + 1, diagonal, 0.3f); }
				}
			}
			for (int b = 0; b < bodyCount; ++b) { pushOut(bodies[b]); }
		}
	}

	void tie(int c0, int r0, int c1, int r1, float length, float firm)
	{
		Vec3& a = p(c0, r0);
		Vec3& b = p(c1, r1);
		const Vec3 d = b - a;
		const float now = d.length();
		if (now < 1e-4f) { return; }
		const bool holdA = r0 == 0, holdB = r1 == 0;  // the top edge is fixed
		if (holdA && holdB) { return; }
		const Vec3 fix = d * (firm * (now - length) / now);
		if (holdA) { b = b - fix; }
		else if (holdB) { a = a + fix; }
		else { a = a + fix * 0.5f; b = b - fix * 0.5f; }
	}

	void pushOut(const Body& body)
	{
		for (size_t i = static_cast<size_t>(cols); i < at.size(); ++i)
		{
			const float low = body.bottom.z + body.radius, high = body.bottom.z + body.height - body.radius;
			const Vec3 spine{body.bottom.x, body.bottom.y, std::fmin(std::fmax(at[i].z, low), std::fmax(low, high))};
			const Vec3 d = at[i] - spine;
			const float far = d.length();
			if (far < body.radius && far > 1e-3f) { at[i] = spine + d * (body.radius / far); }
		}
	}
};
}  // namespace hz
