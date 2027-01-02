#include "HorizonFollow.h"

#include <algorithm>
#include <cmath>

namespace hz::follow
{
namespace
{
constexpr float Deg = 57.29578f, Step = 0.5f, Long = 70;  // how far apart what is remembered of the way lies, and how much of it is
constexpr float First = 2.2f, Next = 1.15f;  // how far behind the player the first of them walks, and each behind the one before
constexpr float DrawTakes = 0.5f, SwingTakes = 0.28f, Reach = 1.15f;

float turnOf(float a) { while (a > 180) { a -= 360; } while (a < -180) { a += 360; } return a; }
void face(Member& m, float dx, float dy, float dt, float quick) { if (dx * dx + dy * dy > 1e-5f) { m.yaw = turnOf(m.yaw + turnOf(std::atan2(dy, dx) * Deg - m.yaw) * (1 - std::exp(-dt * quick))); } }
void become(Member& m, Doing doing, float wait = 0) { m.doing = doing; m.t = 0; m.wait = wait; }
}  // namespace

float Band::dice(float a, float b) { dice_ ^= dice_ << 13; dice_ ^= dice_ >> 17; dice_ ^= dice_ << 5; return a + (b - a) * static_cast<float>(dice_ % 10000u) * 0.0001f; }

void Band::lead(float x, float y, float z)
{
	if (way_.empty()) { way_.push_back({x, y, z, 0, false}); return; }
	const Crumb last = way_.back();
	const float far = std::hypot(x - last.x, y - last.y);
	if (far < Step && std::fabs(z - last.z) < 0.6f) { return; }
	// Nobody walks that far between one moment and the next: a stair, or a door into another place.
	const bool leap = far > 2.5f || std::fabs(z - last.z) > 1.6f;
	way_.push_back({x, y, z, last.d + (leap ? 0.5f : std::max(far, 0.3f)), leap});
	// A very long way is somewhere else altogether.
	if (far > 40) { way_ = {way_.back()}; for (size_t i = 0; i < all.size(); ++i) { all[i].gone = way_[0].d - First; } }
	size_t old = 0;
	while (old + 2 < way_.size() && way_.back().d - way_[old].d > Long) { ++old; }
	if (old > 40) { way_.erase(way_.begin(), way_.begin() + static_cast<std::ptrdiff_t>(old)); }
}

Band::Crumb Band::at(float d) const
{
	if (way_.empty()) { return {0, 0, 0, 0, false}; }
	if (d <= way_.front().d) { return way_.front(); }
	size_t i = static_cast<size_t>(std::lower_bound(way_.begin(), way_.end(), d, [](const Crumb& c, float v) { return c.d < v; }) - way_.begin());
	if (i >= way_.size()) { return way_.back(); }
	const Crumb &a = way_[i - 1], &b = way_[i];
	if (b.leap) { return b; }
	const float t = (d - a.d) / std::max(0.001f, b.d - a.d);
	return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, d, false};
}

void Band::join(int id, float mettle, float hurt)
{
	for (Member& m : all) { if (m.id == id) { m.mettle = mettle; return; } }
	Member m;
	m.id = id; m.mettle = mettle; m.hurt = hurt;
	m.side = (all.size() % 2 ? -1.0f : 1.0f) * dice(0.35f, 0.75f);
	m.gone = (way_.empty() ? 0.0f : way_.back().d) - 7 - 1.6f * static_cast<float>(all.size());
	const Crumb c = at(m.gone);
	m.x = c.x; m.y = c.y; m.z = c.z;
	if (!way_.empty()) { m.yaw = std::atan2(way_.back().y - m.y, way_.back().x - m.x) * Deg; }
	all.push_back(m);
}

void Band::leave(int id) { all.erase(std::remove_if(all.begin(), all.end(), [id](const Member& m) { return m.id == id; }), all.end()); }

void Band::beside(size_t i, float x, float y, float z, float away, const Ground& ground)
{
	Member& m = all[i];
	m.x = x; m.y = y; m.z = z;
	const float a = away + (static_cast<float>(i) - static_cast<float>(all.size() - 1) / 2) * 55;
	for (int k = 0; k < 24; ++k)
	{
		const float b = (a + static_cast<float>((k % 12 + 1) / 2) * (k % 2 ? 30.0f : -30.0f)) / Deg, far = k < 12 ? 1.6f : 1.0f, tx = x + std::cos(b) * far, ty = y + std::sin(b) * far;
		float tz = z;
		bool room = ground(tx, ty, z, tz) && std::fabs(tz - z) < 0.4f;  // not up on the table
		for (size_t o = 0; o < all.size(); ++o) { room = room && (o == i || std::fabs(all[o].z - z) > 2 || std::hypot(all[o].x - tx, all[o].y - ty) > 0.7f); }
		if (room) { m.x = tx; m.y = ty; m.z = tz; return; }
	}
}

void Band::place(float x, float y, float z, float yaw, const Ground& ground)
{
	way_ = {{x, y, z, 0, false}};
	for (size_t i = 0; i < all.size(); ++i)
	{
		Member& m = all[i];
		m.yaw = yaw; m.gone = -First;
		beside(i, x, y, z, yaw + 180, ground);  // behind the player, or wherever else there is room
		if (m.up()) { become(m, Doing::Follow); }
	}
}

void Band::struck(int who, float hurt)
{
	if (who < 0 || who >= static_cast<int>(all.size())) { return; }
	Member& m = all[static_cast<size_t>(who)];
	m.hurt = hurt; m.sore = 0;
	if (hurt > 0.75f && m.up()) { become(m, Doing::Down); m.speed = 0; }
	else if (m.doing == Doing::Draw) { become(m, Doing::Rest, 0.5f); }
}

void Band::walk(Member& m, float x, float y, float speed, float dt, const Ground& ground)
{
	const float far = std::hypot(x - m.x, y - m.y);
	m.speed = 0;
	if (far < 1e-3f || speed <= 0 || dt <= 0) { return; }
	const float dx = (x - m.x) / far, dy = (y - m.y) / far, by = std::min(far, speed * dt), sign = m.side < 0 ? -1.0f : 1.0f;
	for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f})
	{
		const float s = std::sin(turn * sign), c = std::cos(turn), ux = dx * c - dy * s, uy = dx * s + dy * c;
		float z = m.z, ahead = m.z;
		if (!ground(m.x + ux * by, m.y + uy * by, m.z, z) || !ground(m.x + ux * (by + 0.25f), m.y + uy * (by + 0.25f), m.z, ahead)) { continue; }
		m.x += ux * by; m.y += uy * by; m.z += (z - m.z) * std::min(1.0f, dt * 14); m.speed = by / dt;
		return;
	}
}

std::vector<Hit> Band::step(float dt, const std::vector<Foe>& foes, const Ground& ground)
{
	std::vector<Hit> out;
	if (way_.empty()) { return out; }
	const float end = way_.back().d;
	const bool fight = std::any_of(foes.begin(), foes.end(), [](const Foe& f) { return f.stands; });
	for (size_t i = 0; i < all.size(); ++i)
	{
		Member& m = all[i];
		m.t += dt; m.sore += dt;
		m.draw += ((m.doing == Doing::Draw ? 1.0f : 0.0f) - m.draw) * (1 - std::exp(-dt * 12));
		m.swipe += ((m.doing == Doing::Swing ? 1.0f : 0.0f) - m.swipe) * (1 - std::exp(-dt * (m.doing == Doing::Swing ? 20 : 7)));
		const float lame = m.hurt > 0.4f ? 0.62f : 1.0f;
		if (m.doing == Doing::Down)
		{
			// They get up again when it is over, and hold on to the wall for a bit.
			if (fight) { m.t = 0; }
			if (m.t > 5) { m.hurt = std::min(m.hurt, 0.7f); become(m, Doing::Follow); }
			continue;
		}
		if (!fight && m.doing != Doing::Follow) { become(m, Doing::Follow); m.foe = -1; }
		if (m.doing == Doing::Follow)
		{
			if (fight && m.sore > 0.3f)
			{
				// The nearest that somebody else is not already dealing with.
				float least = 16;
				int pick = -1;
				for (size_t f = 0; f < foes.size(); ++f)
				{
					if (!foes[f].stands || foes[f].up > 2 || std::hypot(foes[f].x - way_.back().x, foes[f].y - way_.back().y) > 13) { continue; }  // not if the player has gone on without them
					float far = std::hypot(foes[f].x - m.x, foes[f].y - m.y);
					for (size_t o = 0; o < all.size(); ++o) { if (o != i && all[o].foe == static_cast<int>(f) && all[o].doing != Doing::Follow) { far += 2.5f; } }
					if (far < least) { least = far; pick = static_cast<int>(f); }
				}
				if (pick >= 0) { m.foe = pick; become(m, Doing::Close); }
			}
			if (m.doing == Doing::Follow)
			{
				float want = end - First - Next * static_cast<float>(i);
				// Nobody waits at the foot of a stair that the player has just gone up.
				for (const Crumb& c : way_) { if (c.leap && c.d > m.gone + 1e-3f && c.d > want) { want = c.d; } }
				// Out of sight and out of reach: they catch up when nobody is looking.
				if (end - m.gone > 45) { m.gone = end - 16; const Crumb c = at(m.gone); m.x = c.x; m.y = c.y; m.z = c.z; }
				Crumb to = at(m.gone);
				const float before = m.gone;
				if (m.gone < want)
				{
					// Along the way the player went, a little to one side of it where there is room.
					float off = std::hypot(to.x - m.x, to.y - m.y);
					for (int k = 0; k < 8 && off < 0.9f && m.gone < want; ++k)
					{
						const Crumb next = at(m.gone + 0.3f);
						m.gone = std::min(want, m.gone + 0.3f);
						if (next.leap) { beside(i, next.x, next.y, next.z, m.yaw + 180, ground); m.gone = next.d; to = {m.x, m.y, m.z, m.gone, false}; break; }
						to = next; off = std::hypot(to.x - m.x, to.y - m.y);
					}
				}
				const Crumb on = at(m.gone + 0.8f);
				float ax = on.x - to.x, ay = on.y - to.y;
				const float al = std::hypot(ax, ay);
				float tx = to.x, ty = to.y, z = m.z;
				if (al > 0.1f) { ax /= al; ay /= al; if (ground(to.x - ay * m.side * 1.4f, to.y + ax * m.side * 1.4f, to.z, z)) { tx -= ay * m.side; ty += ax * m.side; } }
				// Close enough already, where the way is too short to string out along.
				if (std::hypot(to.x - way_.back().x, to.y - way_.back().y) < 1.5f && std::fabs(m.z - way_.back().z) < 1.5f && std::hypot(m.x - way_.back().x, m.y - way_.back().y) < 2.6f) { tx = m.x; ty = m.y; }
				const float off = std::hypot(tx - m.x, ty - m.y), behind = std::max(0.0f, want - m.gone) + off;
				// They would sooner stand still than shuffle about.
				m.wait = behind > 1.1f ? 1.0f : behind < 0.25f ? 0.0f : m.wait;
				const float pace = m.wait <= 0 ? 0.0f : std::clamp(behind * 1.3f, 0.9f, 7.2f) * lame, was = std::hypot(tx - m.x, ty - m.y);
				walk(m, tx, ty, pace, dt, ground);
				m.stuck = m.gone > before + 1e-4f || off < 0.6f || pace <= 0 ? 0 : m.stuck + dt;
				if (pace > 0 && was > 0.3f && (m.speed <= 0 || m.stuck > 1)) { m.z += (to.z - m.z) * std::min(1.0f, dt * 6); m.x += (tx - m.x) * std::min(1.0f, dt * 2); m.y += (ty - m.y) * std::min(1.0f, dt * 2); }  // squeezed through somehow
				if (m.speed > 0.2f) { face(m, tx - m.x, ty - m.y, dt, 8); }
				else { face(m, way_.back().x - m.x, way_.back().y - m.y, dt, 2); }
			}
		}
		if (m.doing == Doing::Follow) { continue; }
		const Foe* const f = m.foe >= 0 && m.foe < static_cast<int>(foes.size()) ? &foes[static_cast<size_t>(m.foe)] : nullptr;
		if (!f || !f->stands || (m.doing == Doing::Close && (m.t > 6 || f->up > 2.4f || std::hypot(f->x - way_.back().x, f->y - way_.back().y) > 15))) { m.foe = -1; become(m, Doing::Follow); continue; }
		const float dx = f->x - m.x, dy = f->y - m.y, far = std::hypot(dx, dy), close = f->bulk + Reach;
		switch (m.doing)
		{
		case Doing::Close:
			if (far > close) { walk(m, f->x, f->y, (far > close + 2 ? 5.2f : 3.0f) * lame, dt, ground); } else { m.speed = 0; }
			face(m, dx, dy, dt, 10);
			if (far <= close + 0.1f) { become(m, Doing::Draw); }
			break;
		case Doing::Draw:
			m.speed = 0; face(m, dx, dy, dt, 9);
			if (m.t > DrawTakes) { become(m, Doing::Swing); if (far < close + 0.7f) { out.push_back({static_cast<int>(i), m.foe, (0.14f + 0.19f * m.mettle) * dice(0.8f, 1.2f)}); } }
			break;
		case Doing::Swing:
			m.speed = 0;
			if (m.t > SwingTakes) { become(m, Doing::Rest, dice(1.2f, 2.6f)); }
			break;
		default:
			// Back out of reach, and round to where the others are not.
			face(m, dx, dy, dt, 8);
			if (far < close + 1.1f) { walk(m, m.x - dx + dy * m.side, m.y - dy - dx * m.side, 1.5f, dt, ground); } else { m.speed = 0; }
			if (m.t > m.wait) { become(m, Doing::Close); }
			break;
		}
	}
	// Nobody stands inside anybody else, or inside the player.
	const Crumb& you = way_.back();
	for (size_t i = 0; i < all.size(); ++i)
	{
		Member& m = all[i];
		if (!m.up()) { continue; }
		auto apart = [&](float x, float y, float room)
		{
			const float ox = m.x - x, oy = m.y - y, far = std::hypot(ox, oy);
			float z = m.z;
			if (far < 1e-3f || far > room) { return; }
			const float by = std::min(room - far, 2.5f * dt);
			if (ground(m.x + ox / far * (by + 0.2f), m.y + oy / far * (by + 0.2f), m.z, z)) { m.x += ox / far * by; m.y += oy / far * by; }
		};
		for (size_t j = 0; j < all.size(); ++j) { if (j != i && all[j].up()) { apart(all[j].x, all[j].y, 0.7f); } }
		apart(you.x, you.y, 0.85f);
	}
	return out;
}
}  // namespace hz::follow
