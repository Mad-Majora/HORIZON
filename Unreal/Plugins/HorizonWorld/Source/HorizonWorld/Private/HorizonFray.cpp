#include "HorizonFray.h"

#include <algorithm>
#include <cmath>

namespace hz::fray
{
namespace
{
constexpr float Deg = 57.29578f;
constexpr int Kinds = kKinds;

Temper make(int kind)
{
	Temper t;
	switch (kind)
	{
	case 0:  // hare
		t.life = 0.3f; t.hurry = 13; t.shy = true; t.bulk = 0.15f; t.tall = 0.14f; break;
	case 1:  // deer
		t.life = 1.1f; t.hurry = 13; t.shy = true; t.bulk = 0.35f; t.tall = 0.8f; break;
	case 2:  // boar: straight at you, and past
		t.life = 2.6f; t.speed = 2.2f; t.hurry = 7; t.ring = 9; t.near = 10; t.reach = 0.55f; t.draw = 0.8f; t.spring = 1.5f; t.leap = 14; t.rest = 1.6f; t.power = 0.13f; t.bulk = 0.4f; t.tall = 0.5f; t.nerve = 0.4f; t.gives = 30; t.charges = true; break;
	case 3:  // goat
		t.life = 0.9f; t.hurry = 10; t.shy = true; t.bulk = 0.3f; t.tall = 0.55f; break;
	case 4:  // aurochs, if somebody is foolish
		t.life = 7; t.speed = 2; t.hurry = 8; t.ring = 12; t.near = 14; t.reach = 0.8f; t.draw = 1.2f; t.spring = 2; t.leap = 20; t.rest = 2.4f; t.power = 0.28f; t.bulk = 0.8f; t.tall = 1; t.nerve = 0.3f; t.gives = 35; t.charges = true; break;
	case 5:  // wolf: round and round, and then one of them
		t.life = 1.7f; t.speed = 3.4f; t.hurry = 8; t.ring = 4.6f; t.near = 3; t.reach = 1.3f; t.draw = 0.55f; t.spring = 0.4f; t.leap = 2.7f; t.rest = 1.1f; t.power = 0.075f; t.bulk = 0.3f; t.tall = 0.5f; t.nerve = 0.45f; t.gives = 55; break;
	case 6:  // bear
		t.life = 8; t.speed = 2.4f; t.hurry = 7.5f; t.ring = 4; t.near = 2.7f; t.reach = 2.1f; t.draw = 0.95f; t.spring = 0.4f; t.leap = 1.4f; t.rest = 1.5f; t.power = 0.2f; t.bulk = 0.7f; t.tall = 0.8f; t.nerve = 0.8f; t.gives = 45; break;
	case 7:  // troll: slow, and everything it does is enough
		t.life = 15; t.speed = 1.9f; t.hurry = 3.7f; t.ring = 4.4f; t.near = 3.4f; t.reach = 3.1f; t.draw = 1.35f; t.spring = 0.45f; t.leap = 1; t.rest = 2.1f; t.power = 0.36f; t.bulk = 0.7f; t.tall = 1.5f; t.nerve = 0.9f; t.gives = 32; t.hide = 0.45f; break;
	case 8:  // gryphon: down out of the sky, and up again
		t.life = 6.5f; t.speed = 5; t.hurry = 12; t.ring = 13; t.near = 15; t.reach = 1.9f; t.draw = 1; t.spring = 0.95f; t.leap = 13; t.rest = 2; t.power = 0.19f; t.bulk = 0.7f; t.tall = 1.1f; t.nerve = 0.6f; t.gives = 70; t.flies = true; break;
	case 9:  // wight: it does not hurry, and it does not stop
		t.life = 3.4f; t.speed = 1.1f; t.hurry = 1.7f; t.ring = 2.6f; t.near = 2.1f; t.reach = 1.8f; t.draw = 1.05f; t.spring = 0.35f; t.leap = 0.6f; t.rest = 1.6f; t.power = 0.14f; t.bulk = 0.3f; t.tall = 1.1f; t.nerve = 2; t.gives = 28; t.hide = 0.3f; t.atOnce = 2; break;
	case 10:  // wyrm
		t.life = 34; t.speed = 2.6f; t.hurry = 6.2f; t.ring = 7; t.near = 5.6f; t.reach = 4.8f; t.draw = 1.25f; t.spring = 0.45f; t.leap = 1.6f; t.rest = 2; t.power = 0.45f; t.bulk = 1.4f; t.tall = 1.7f; t.nerve = 0.9f; t.gives = 60; t.hide = 0.5f; break;
	case kRats:
		t.life = 0.35f; t.speed = 2; t.hurry = 4.5f; t.ring = 2.3f; t.near = 1.6f; t.reach = 0.85f; t.draw = 0.35f; t.spring = 0.3f; t.leap = 1.2f; t.rest = 0.9f; t.power = 0.018f; t.bulk = 0.13f; t.tall = 0.1f; t.nerve = 0.6f; t.atOnce = 3; t.den = true; break;
	case kBats:
		t.life = 0.2f; t.speed = 3; t.hurry = 4; t.ring = 1.9f; t.near = 2.1f; t.reach = 0.7f; t.draw = 0.25f; t.spring = 0.45f; t.leap = 2; t.rest = 0.3f; t.power = 0.01f; t.bulk = 0.12f; t.tall = 0.05f; t.nerve = 0.4f; t.atOnce = 4; t.flies = true; t.high = 1.75f; t.den = true; break;
	case kSpiders:  // as big as a dog, and it jumps
		t.life = 2.6f; t.speed = 2.6f; t.hurry = 5; t.ring = 3.2f; t.near = 2.7f; t.reach = 1.25f; t.draw = 0.7f; t.spring = 0.38f; t.leap = 2.3f; t.rest = 1.3f; t.power = 0.11f; t.bulk = 0.42f; t.tall = 0.4f; t.nerve = 2; break;
	case kDead:
		t.life = 2.2f; t.speed = 0.9f; t.hurry = 1.3f; t.ring = 2.3f; t.near = 1.9f; t.reach = 1.65f; t.draw = 0.95f; t.spring = 0.35f; t.leap = 0.5f; t.rest = 1.5f; t.power = 0.11f; t.bulk = 0.28f; t.tall = 1.1f; t.nerve = 2; t.hide = 0.3f; t.atOnce = 2; break;
	case kKeeper:  // it was a soldier, or somebody who had one
		t.life = 10; t.speed = 1.3f; t.hurry = 2.6f; t.ring = 3; t.near = 2.5f; t.reach = 2.25f; t.draw = 1.05f; t.spring = 0.35f; t.leap = 0.9f; t.rest = 1.4f; t.power = 0.24f; t.bulk = 0.3f; t.tall = 1.15f; t.nerve = 2; t.hide = 0.3f; break;
	case kFists:  // one against one, and nobody means to kill anybody
		t.life = 5.5f; t.parry = 0.5f; t.speed = 1.5f; t.hurry = 3.2f; t.ring = 1.9f; t.near = 1.45f; t.reach = 1.3f; t.draw = 0.42f; t.spring = 0.22f; t.leap = 0.35f; t.rest = 0.65f; t.power = 0.085f; t.bulk = 0.28f; t.tall = 1.25f; t.nerve = 2; t.gives = 14; break;
	case kToughs:
		t.life = 2.8f; t.parry = 0.35f; t.speed = 1.6f; t.hurry = 4.6f; t.ring = 2.8f; t.near = 1.9f; t.reach = 1.7f; t.draw = 0.7f; t.spring = 0.28f; t.leap = 0.7f; t.rest = 1; t.power = 0.12f; t.bulk = 0.3f; t.tall = 1.15f; t.nerve = 0.5f; t.gives = 32; break;
	default:  // serpent
		t.life = 22; t.speed = 2.5f; t.hurry = 6; t.ring = 6; t.near = 5.4f; t.reach = 5; t.draw = 1.15f; t.spring = 0.4f; t.leap = 0.6f; t.rest = 2; t.power = 0.32f; t.bulk = 0.8f; t.tall = 1; t.nerve = 0.6f; t.gives = 20; t.swims = true; break;
	}
	return t;
}

float near0(float v) { return std::max(v, 1e-4f); }
float turnOf(float a) { while (a > 180) { a -= 360; } while (a < -180) { a += 360; } return a; }
}  // namespace

const Temper& temper(int kind)
{
	static const std::vector<Temper> all = [] { std::vector<Temper> v; for (int k = 0; k < Kinds; ++k) { v.push_back(make(k)); } return v; }();
	return all[static_cast<size_t>(std::clamp(kind, 0, Kinds - 1))];
}

Fray::Fray(int kind, uint32_t seed) : kind_(kind), dice_(seed * 2654435761u + 12345u) {}

float Fray::dice(float a, float b)
{
	dice_ ^= dice_ << 13; dice_ ^= dice_ >> 17; dice_ ^= dice_ << 5;
	if (dice_ == 0) { dice_ = 77; }
	return a + (b - a) * static_cast<float>(dice_ % 10000u) * 0.0001f;
}

int Fray::add(float x, float y, float yaw)
{
	Animal a;
	a.x = x; a.y = y; a.yaw = yaw;
	a.life = temper(kind_).life * dice(0.9f, 1.15f);
	a.side = dice(0, 1) < 0.5f ? -1.0f : 1.0f;
	a.wait = dice(0, 1.5f);
	all.push_back(a);
	return static_cast<int>(all.size()) - 1;
}

int Fray::standing() const { int n = 0; for (const Animal& a : all) { n += a.up_() ? 1 : 0; } return n; }

float Fray::warning() const
{
	float most = -1;
	for (const Animal& a : all) { if (a.mood == Mood::Draw) { most = std::max(most, std::min(1.0f, a.t / temper(kind_).draw)); } }
	return most;
}

void Fray::become(Animal& a, Mood mood, float wait) { a.mood = mood; a.t = 0; a.wait = wait; a.landed = false; }

void Fray::face(Animal& a, float dx, float dy, float dt, float quick)
{
	if (dx * dx + dy * dy < 1e-6f) { return; }
	const float off = turnOf(std::atan2(dy, dx) * Deg - a.yaw);
	a.yaw = turnOf(a.yaw + off * (1 - std::exp(-dt * quick)));
}

void Fray::move(Animal& a, float dx, float dy, float speed, float dt, const Ground& open)
{
	const float far = std::sqrt(dx * dx + dy * dy);
	a.speed = 0;
	if (far < 1e-4f || speed <= 0) { return; }
	dx /= far; dy /= far;
	// Around whatever is in the way.
	for (const float turn : {0.0f, 0.7f, -0.7f, 1.4f, -1.4f, 2.1f, -2.1f})
	{
		const float s = std::sin(turn * a.side), c = std::cos(turn), x = dx * c - dy * s, y = dx * s + dy * c;
		const float nx = a.x + x * speed * dt, ny = a.y + y * speed * dt;
		if (!open(nx + x * 0.4f, ny + y * 0.4f)) { continue; }
		a.x = nx; a.y = ny; a.speed = speed;
		return;
	}
}

// Mostly whoever is nearest, and the player a little more than the rest.
void Fray::choose(Animal& a, float px, float py, bool reachable)
{
	a.at = -1;
	if (others.empty() || kind_ == kFists) { return; }
	float least = reachable ? std::hypot(px - a.x, py - a.y) * dice(0.5f, 1.3f) : 1e9f;
	for (size_t i = 0; i < others.size(); ++i)
	{
		if (!others[i].up) { continue; }
		const float far = std::hypot(others[i].x - a.x, others[i].y - a.y) * dice(0.7f, 1.5f);
		if (far < least && far < 30) { least = far; a.at = static_cast<int>(i); }
	}
}

std::vector<Blow> Fray::step(float dt, float px, float py, float raised, const Ground& open)
{
	std::vector<Blow> out;
	const Temper& k = temper(kind_);
	calm_ -= dt;
	int busy = 0;
	float nearest = 1e9f;
	for (const Animal& a : all)
	{
		busy += a.mood == Mood::Close || a.mood == Mood::Draw || a.mood == Mood::Spring ? 1 : 0;
		if (a.up_() && a.mood != Mood::Flee) { nearest = std::min(nearest, std::hypot(px - a.x, py - a.y)); }
	}
	const int many = standing(), most = k.atOnce + (many >= 6 ? 1 : 0);
	const bool within = k.flies || raised < (kind_ == 7 || kind_ == 10 ? 3.5f : 2.0f);

	for (size_t i = 0; i < all.size(); ++i)
	{
		Animal& a = all[i];
		a.t += dt; a.sore += dt;
		a.pain = std::max(0.0f, a.pain - dt * k.life * 0.04f);
		if (a.at >= static_cast<int>(others.size()) || (a.at >= 0 && !others[static_cast<size_t>(a.at)].up) || (a.at < 0 && !within && a.mood == Mood::Circle && a.t > 0.5f)) { choose(a, px, py, within); }
		const Other* const on = a.at < 0 || a.mood == Mood::Flee ? nullptr : &others[static_cast<size_t>(a.at)];
		const bool reachable = on || within;
		const float above = on ? 0.0f : raised;
		const float dx = (on ? on->x : px) - a.x, dy = (on ? on->y : py) - a.y, far = near0(std::hypot(dx, dy)), ux = dx / far, uy = dy / far;
		float high = k.flies && end_ == End::None ? k.high : 0.0f;
		switch (a.mood)
		{
		case Mood::Come:
			move(a, dx, dy, far > k.ring * 2.2f ? k.hurry : k.speed, dt, open);
			face(a, dx, dy, dt, 6);
			if (far < k.ring * 1.15f || (a.t > 1 && a.speed <= 0)) { become(a, Mood::Circle, dice(0.3f, 1.6f)); }
			break;
		case Mood::Circle:
		{
			// Around the player, keeping their distance, and looking at them.
			const float in = std::clamp((far - k.ring) * 0.8f, -1.0f, 1.0f);
			if (far > k.ring * 2.4f) { become(a, Mood::Come); break; }
			if (!reachable) { move(a, -uy * a.side, ux * a.side, k.speed * 0.5f, dt, open); face(a, dx, dy, dt, 5); break; }
			move(a, -uy * a.side + ux * in * 1.3f, ux * a.side + uy * in * 1.3f, k.speed * (many > 1 || k.flies ? 1.0f : 0.55f), dt, open);
			if (k.flies) { face(a, -uy * a.side, ux * a.side, dt, 4); } else { face(a, dx, dy, dt, 7); }
			if (a.t > a.wait && calm_ <= 0 && busy < most) { choose(a, px, py, within); become(a, Mood::Close); ++busy; }
			break;
		}
		case Mood::Close:
			if (!reachable || a.t > 5) { become(a, Mood::Circle, dice(0.5f, 1.5f)); break; }
			if (far > k.near) { move(a, dx, dy, k.hurry * (kind_ == 9 ? 1.0f : 0.8f), dt, open); }
			face(a, dx, dy, dt, 9);
			if (far <= k.near) { become(a, Mood::Draw); a.speed = 0; }
			break;
		case Mood::Draw:
			a.speed = 0;
			high = k.flies ? k.high * 1.1f : 0.0f;
			face(a, dx, dy, dt, a.t < k.draw * 0.75f ? 10.0f : 3.0f);
			if (a.t >= k.draw)
			{
				become(a, Mood::Spring);
				const float yaw = a.yaw / Deg;
				a.goX = std::cos(yaw); a.goY = std::sin(yaw); a.from = a.up;
				// Somebody running across in front of a dive is led a little.
				if (k.flies) { a.goX = ux; a.goY = uy; }
			}
			break;
		case Mood::Spring:
		{
			const float pace = k.flies ? std::min(k.leap * 1.15f, far + 1.0f) / k.spring : k.leap / k.spring;
			const bool stop = !k.charges && far < k.bulk + 0.55f;
			if (!stop) { move(a, a.goX, a.goY, pace, dt, open); }
			if (k.flies) { a.up = a.from * (1 - std::min(1.0f, a.t / k.spring)); high = a.up; }
			else if (kind_ == 5 || kind_ == kSpiders) { a.up = 0.45f * std::sin(std::min(1.0f, a.t / k.spring) * 3.14159f); high = a.up; }
			const bool now = k.charges ? true : a.t >= k.spring * (k.flies ? 0.7f : 0.55f);
			if (now && !a.landed && above < 2.0f + (kind_ == 7 || kind_ == 10 ? 1.5f : 0.0f) + a.up)
			{
				const float ahead = ux * a.goX + uy * a.goY;
				if (far < k.reach + (k.charges ? k.bulk : 0.0f) && ahead > (k.charges ? 0.0f : 0.5f))
				{
					a.landed = true;
					out.push_back({static_cast<int>(i), k.power * dice(0.75f, 1.25f), a.x, a.y, k.power > 0.12f, a.at});
				}
			}
			if (a.t >= k.spring) { become(a, Mood::Rest, k.rest * dice(0.85f, 1.2f)); calm_ = many > 1 ? dice(0.15f, 0.9f) : 0.2f; a.side = -a.side; }
			break;
		}
		case Mood::Rest:
			// Open to whoever is quick. Small ones back away.
			if ((kind_ == 5 || k.den) && a.t > 0.45f) { move(a, -dx, -dy, k.speed, dt, open); }
			else { a.speed = 0; }
			if (!k.den) { high = 0; }
			face(a, dx, dy, dt, k.charges ? (a.t > 0.5f ? 6.0f : 0.5f) : 4.0f);
			if (a.t > a.wait) { become(a, Mood::Circle, dice(0.2f, many > 1 ? 2.2f : 0.9f)); }
			break;
		case Mood::Flee:
			high = k.flies ? k.high * 2 : 0.0f;
			if (k.den && a.t > 2.5f) { become(a, Mood::Gone); break; }
			if (a.wait > 0) { a.wait -= dt; a.speed = 0; break; }
			move(a, -dx + dy * 0.25f * a.side, -dy - dx * 0.25f * a.side, k.hurry * (a.life < k.life * 0.5f ? 0.72f : 1.0f), dt, open);
			face(a, -dx, -dy, dt, 8);
			if (far > 75 || (far > 25 && a.t > 14) || a.t > 25) { become(a, Mood::Gone); }
			break;
		case Mood::Eat:
			a.speed = 0; high = 0;
			if (a.t > 14) { become(a, Mood::Flee); }
			break;
		case Mood::Down: a.speed = 0; high = 0; break;
		case Mood::Gone: break;
		}
		if (a.mood != Mood::Spring) { a.up += std::clamp(high - a.up, -9.0f * dt, 6.0f * dt); }
	}
	// Nobody stands inside anybody else, or inside the player.
	for (size_t i = 0; i < all.size(); ++i)
	{
		Animal& a = all[i];
		if (!a.up_()) { continue; }
		auto apart = [&](float x, float y, float room)
		{
			const float ox = a.x - x, oy = a.y - y, far = near0(std::hypot(ox, oy));
			if (far < room && open(a.x + ox / far * 0.3f, a.y + oy / far * 0.3f)) { const float by = std::min(room - far, 3 * dt); a.x += ox / far * by; a.y += oy / far * by; }
		};
		for (size_t j = 0; j < all.size(); ++j) { if (j != i && all[j].up_()) { apart(all[j].x, all[j].y, k.bulk * 2.4f); } }
		if (a.up < 1.5f && a.mood != Mood::Spring && raised < 2) { apart(px, py, k.bulk + 0.5f); }
		if (a.up < 1.5f && a.mood != Mood::Spring) { for (const Other& o : others) { if (o.up) { apart(o.x, o.y, k.bulk + 0.4f); } } }
	}

	if (end_ != End::None) { return out; }
	if (std::none_of(all.begin(), all.end(), [](const Animal& a) { return a.up_() && a.mood != Mood::Flee; })) { end_ = End::Won; return out; }
	if (k.shy) { return out; }
	away_ = !within && others.empty() ? away_ + dt : std::max(0.0f, away_ - dt * 2);
	met_ = met_ || nearest < k.ring * 2;
	far_ = nearest > k.gives + (met_ ? 0.0f : 35.0f) ? far_ + dt : 0;
	if (away_ > 10 || far_ > 2.5f) { end_ = End::Left; for (Animal& a : all) { if (a.up_()) { become(a, Mood::Flee, dice(0, 0.8f)); } } }
	return out;
}

bool Fray::hit(int who, float force, bool arrow)
{
	if (who < 0 || who >= static_cast<int>(all.size())) { return false; }
	Animal& a = all[static_cast<size_t>(who)];
	if (!a.up_()) { return false; }
	const Temper& k = temper(kind_);
	if (arrow) { force *= k.hide; }
	a.parried = !arrow && (a.mood == Mood::Circle || a.mood == Mood::Close || a.mood == Mood::Draw) && k.parry > 0 && dice(0, 1) < k.parry;
	if (a.parried) { a.life = std::max(0.05f, a.life - force * 0.25f); if (talks_) { talks_ = false; calm_ = 0; } return false; }
	if (a.mood == Mood::Rest || a.mood == Mood::Eat) { force *= 1.35f; }
	if (talks_) { talks_ = false; calm_ = 0; }
	a.life -= force; a.pain += force; a.sore = 0;
	const bool down = a.life <= 0;
	if (down) { become(a, Mood::Down); ++felled_; }
	const int began = static_cast<int>(all.size());
	const bool shaken = began > 1 ? static_cast<float>(felled_) >= k.nerve * static_cast<float>(began) : a.life < k.life * (1 - k.nerve);
	if (k.shy || shaken) { for (Animal& b : all) { if (b.up_() && b.mood != Mood::Flee) { become(b, Mood::Flee, dice(0, 0.4f)); } } return down; }
	if (down) { return true; }
	if (a.mood == Mood::Eat) { for (Animal& b : all) { if (b.mood == Mood::Eat) { become(b, Mood::Circle, dice(0, 0.6f)); } } end_ = End::None; }
	// A good blow puts them off theirs.
	else if (a.pain > std::max(0.9f, k.life * 0.22f) && a.mood != Mood::Spring) { a.pain = 0; if (a.mood != Mood::Flee) { become(a, Mood::Rest, 0.7f); } }
	return false;
}

void Fray::feast() { for (Animal& a : all) { if (a.up_() && a.mood != Mood::Flee) { become(a, Mood::Eat); a.t = dice(0, 3); } } if (end_ == End::None) { end_ = End::Left; } }
void Fray::hold(float seconds) { for (Animal& a : all) { become(a, Mood::Circle, a.wait + seconds); } calm_ = std::max(calm_, seconds); }
void Fray::scatter() { for (Animal& a : all) { if (a.up_() && a.mood != Mood::Flee) { become(a, Mood::Flee, dice(0, 0.3f)); } } if (end_ == End::None) { end_ = End::Left; } }
}  // namespace hz::fray
