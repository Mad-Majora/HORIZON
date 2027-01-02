#include "HorizonNoise.h"

#include <algorithm>
#include <cmath>

namespace hz::noise
{
namespace
{
constexpr float Tau = 6.2831853f;
using Wave = std::vector<float>;

struct Dice
{
	uint32_t s;
	explicit Dice(uint32_t seed) : s(seed * 2654435761u + 12345u) {}
	float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s >> 8) / 16777216.0f; }
	float operator()(float a, float b) { return a + (b - a) * (*this)(); }
	float hiss() { return (*this)() * 2 - 1; }
};

/** Lets through what lies below, around or above a pitch. */
struct Sieve
{
	float low = 0, band = 0, high = 0;
	void run(float in, float pitch, float width)  // width: 2 wide, 0.05 ringing
	{
		const float f = 2 * std::sin(Tau / 2 * std::min(pitch, Rate * 0.16f) / Rate);
		for (int i = 0; i < 2; ++i)
		{
			low += f * 0.5f * band;
			high = in - low - width * band;
			band += f * 0.5f * high;
		}
	}
};

size_t samples(float seconds) { return static_cast<size_t>(seconds * Rate); }
float secs(size_t i) { return static_cast<float>(i) / Rate; }
float sine(float turns) { return std::sin(Tau * (turns - std::floor(turns))); }
/** Rises for a moment and then dies away. */
float pluck(float t, float rise, float fall) { return t < 0 ? 0 : std::min(1.0f, t / rise) * std::exp(-std::max(0.0f, t - rise) / fall); }

void level(Wave& w, float peak)
{
	float most = 1e-6f;
	for (float v : w) { most = std::max(most, std::fabs(v)); }
	for (float& v : w) { v *= peak / most; }
}

/** Folds the last second over the first, so that it can go round. */
Wave round(Wave w)
{
	const size_t fold = samples(1), n = w.size() - fold;
	for (size_t i = 0; i < fold; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(fold);
		w[i] = w[i] * std::sin(t * Tau / 4) + w[n + i] * std::cos(t * Tau / 4);
	}
	w.resize(n);
	return w;
}

/** Takes the hiss off: nothing much is left above the pitch. */
void soften(Wave& w, float pitch)
{
	Sieve a, b;
	for (float& v : w) { a.run(v, pitch, 1.4f); b.run(a.low, pitch, 1.4f); v = b.low; }
}

void ring(Wave& w, float at, float pitch, float loud, float fall, float rise = 0.001f, float slide = 0)
{
	float turns = 0;
	for (size_t i = samples(at); i < w.size(); ++i)
	{
		const float t = secs(i) - at;
		if (t > fall * 8 + rise) { break; }
		turns += (pitch + slide * t) / Rate;
		w[i] += loud * pluck(t, rise, fall) * sine(turns);
	}
}

void puff(Wave& w, Dice& d, float at, float pitch, float width, float loud, float fall, float rise = 0.001f)
{
	Sieve s;
	for (size_t i = samples(at); i < w.size(); ++i)
	{
		const float t = secs(i) - at;
		if (t > fall * 8 + rise) { break; }
		s.run(d.hiss(), pitch, width);
		w[i] += loud * pluck(t, rise, fall) * s.band;
	}
}

/** Somebody's voice, going on at a pitch from one second to another: a buzz, shaped by the mouth. */
void voice(Wave& w, float from, float to, float pitch, float end, float first, float second, float loud, float rough, Dice& d)
{
	Sieve a, b;
	float turns = d();
	for (size_t i = samples(from); i < w.size() && secs(i) < to; ++i)
	{
		const float t = (secs(i) - from) / (to - from);
		turns += (pitch + (end - pitch) * t) * (1 + rough * d.hiss()) / Rate;
		const float buzz = (turns - std::floor(turns)) * 2 - 1 + 0.15f * d.hiss(), shape = std::sin(t * Tau / 2);
		a.run(buzz, first, 0.25f);
		b.run(buzz, second, 0.2f);
		w[i] += loud * shape * (a.band + 0.5f * b.band);
	}
}
}  // namespace

std::vector<float> bed(Bed kind)
{
	Dice d(static_cast<uint32_t>(kind) + 77u);
	const float length = kind == Bed::Voices ? 17.0f : 11.0f;
	Wave w(samples(length), 0.0f);
	switch (kind)
	{
	case Bed::Wind:
	{
		Sieve low, high;
		for (size_t i = 0; i < w.size(); ++i)
		{
			const float t = secs(i), gust = 0.5f + 0.28f * sine(t * 0.2f) + 0.22f * sine(t * 0.5f + 0.3f), in = d.hiss();
			low.run(in, 160 + 130 * gust, 0.7f);
			high.run(in, 420 + 420 * gust, 0.22f);
			w[i] = low.band * (0.5f + 0.5f * gust) + high.band * 0.22f * gust * gust;
		}
		soften(w, 1100);
		level(w, 0.8f);
		break;
	}
	case Bed::Leaves:
	{
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i)
		{
			const float t = secs(i), gust = 0.5f + 0.3f * sine(t * 0.3f + 0.2f) + 0.2f * sine(t * 0.7f);
			s.run(d.hiss(), 2300 + 900 * gust, 0.9f);
			w[i] = s.band * (0.15f + gust * gust) * (0.6f + 0.4f * d());
		}
		level(w, 0.6f);
		break;
	}
	case Bed::Rain:
	{
		Sieve s;
		for (float& v : w) { s.run(d.hiss(), 3000, 1.6f); v = 0.16f * s.band + 0.05f * s.low; }
		soften(w, 5200);
		for (int i = 0; i < 1500; ++i) { ring(w, d(0, length), d(900, 3600), d(0.01f, 0.09f) * d(), d(0.002f, 0.009f), 0.0005f); }
		level(w, 0.7f);
		break;
	}
	case Bed::River:
	{
		Sieve a, b;
		for (size_t i = 0; i < w.size(); ++i)
		{
			const float in = d.hiss(), t = secs(i);
			a.run(in, 420 + 90 * sine(t * 0.4f), 0.9f);
			b.run(in, 1300 + 250 * sine(t * 0.7f + 0.4f), 0.8f);
			w[i] = 0.26f * a.band + 0.1f * b.band;
		}
		soften(w, 2400);
		// Bubbles: short notes that rise as they close.
		for (int i = 0; i < 420; ++i) { const float p = d(300, 1100); ring(w, d(0, length), p, d(0.02f, 0.11f), d(0.012f, 0.04f), 0.004f, p * d(2, 9)); }
		level(w, 0.7f);
		break;
	}
	case Bed::Fire:
	{
		Sieve low, high;
		for (size_t i = 0; i < w.size(); ++i)
		{
			const float in = d.hiss(), t = secs(i), lick = 0.6f + 0.25f * sine(t * 1.1f) + 0.15f * sine(t * 2.7f + 0.2f);
			low.run(in, 110 + 50 * lick, 0.8f);
			high.run(in, 900, 1.2f);
			w[i] = 0.5f * low.band * lick + 0.03f * high.band;
		}
		for (int i = 0; i < 190; ++i) { puff(w, d, d(0, length), d(900, 3400), 0.5f, d(0.1f, 1.0f) * d(), d(0.002f, 0.012f), 0.0004f); }
		level(w, 0.8f);
		break;
	}
	case Bed::Voices:
	{
		// Many people talking at once, none of whom can be made out.
		for (int who = 0; who < 15; ++who)
		{
			const float own = who % 2 ? d(95, 135) : d(170, 230), near = d(0.35f, 1);
			for (float t = d(0, 1.5f); t < length - 0.3f;)
			{
				const int words = 4 + static_cast<int>(d() * 9);
				float pitch = own * d(1.0f, 1.25f);
				for (int i = 0; i < words && t < length - 0.3f; ++i)
				{
					const float last = d(0.09f, 0.22f), next = pitch * d(0.9f, 1.08f);
					voice(w, t, t + last, pitch, next, d(320, 750), d(950, 2100), near, 0.02f, d);
					pitch = next * 0.985f;
					t += last + d(0.01f, 0.07f);
				}
				t += d(0.4f, 2.6f);
			}
		}
		Sieve s;
		for (float& v : w) { s.run(v, 1500, 1.3f); v = s.low; }
		level(w, 0.7f);
		break;
	}
	default:
	{
		for (int who = 0; who < 6; ++who)
		{
			const float pitch = d(3300, 3800), loud = d(0.2f, 1), pace = d(0.42f, 0.75f);
			for (float t = d(0, pace); t < length; t += pace * d(0.95f, 1.08f)) { for (int i = 0; i < 3; ++i) { ring(w, t + 0.035f * static_cast<float>(i), pitch, loud, 0.008f, 0.006f); } }
		}
		level(w, 0.5f);
		break;
	}
	}
	return round(std::move(w));
}

std::vector<float> hit(Hit kind, int take)
{
	Dice d(static_cast<uint32_t>(kind) * 31u + static_cast<uint32_t>(take) + 400u);
	Wave w;
	auto make = [&w](float seconds) { w.assign(samples(seconds), 0.0f); };
	switch (kind)
	{
	case Hit::Step:
		make(0.3f);
		puff(w, d, 0, d(150, 210), 0.7f, 1, 0.035f, 0.006f);
		puff(w, d, 0.02f, d(1500, 2300), 1.2f, 0.22f, 0.04f, 0.02f);  // grass
		soften(w, 3000);
		level(w, 0.6f);
		break;
	case Hit::StepStone:
		make(0.25f);
		puff(w, d, 0, d(190, 260), 0.5f, 1, 0.02f, 0.002f);
		puff(w, d, 0, d(1300, 1900), 0.6f, 0.4f, 0.012f);
		puff(w, d, d(0.05f, 0.08f), d(900, 1400), 0.7f, 0.25f, 0.018f, 0.004f);
		level(w, 0.6f);
		break;
	case Hit::StepWood:
		make(0.35f);
		ring(w, 0, d(95, 120), 1, 0.045f, 0.002f, -60);
		ring(w, 0, d(230, 290), 0.5f, 0.028f);
		puff(w, d, 0, 900, 0.7f, 0.3f, 0.01f);
		level(w, 0.7f);
		break;
	case Hit::StepSnow:
		make(0.4f);
		for (int i = 0; i < 46; ++i) { const float t = d(); puff(w, d, 0.01f + 0.2f * t, d(700, 3000), 0.6f, std::sin(t * Tau / 2) * d(0.2f, 1), d(0.002f, 0.007f)); }
		puff(w, d, 0, 180, 0.8f, 0.5f, 0.05f, 0.02f);
		level(w, 0.5f);
		break;
	case Hit::StepWater: case Hit::Splash:
	{
		const bool big = kind == Hit::Splash;
		make(big ? 1.4f : 0.6f);
		puff(w, d, 0, big ? 500 : 800, 1.1f, 1, big ? 0.16f : 0.06f, big ? 0.02f : 0.01f);
		puff(w, d, 0.03f, 2600, 1.2f, 0.5f, big ? 0.22f : 0.08f, 0.03f);
		for (int i = 0; i < (big ? 30 : 9); ++i) { const float p = d(350, 1300); ring(w, d(0.05f, big ? 0.9f : 0.35f), p, d(0.05f, 0.3f), d(0.012f, 0.03f), 0.003f, p * 6); }
		level(w, big ? 0.9f : 0.6f);
		break;
	}
	case Hit::Hoof:
		make(0.3f);
		ring(w, 0, d(75, 95), 1, 0.05f, 0.002f, -120);
		puff(w, d, 0, d(520, 760), 0.25f, 0.9f, 0.022f);
		puff(w, d, 0.004f, 1900, 0.6f, 0.2f, 0.01f);
		level(w, 0.8f);
		break;
	case Hit::Hammer:
		make(0.3f);
		ring(w, 0, d(330, 420), 0.8f, 0.03f);
		ring(w, 0, d(800, 980), 0.4f, 0.016f);
		puff(w, d, 0, 1500, 0.6f, 0.8f, 0.008f);
		level(w, 0.8f);
		break;
	case Hit::Anvil:
	{
		make(1.6f);
		const float p = d(880, 940), of[] = {1, 2.76f, 4.1f, 5.4f, 7.2f}, loud[] = {0.5f, 1, 0.5f, 0.55f, 0.25f}, fall[] = {0.3f, 0.34f, 0.2f, 0.16f, 0.08f};
		for (int i = 0; i < 5; ++i) { ring(w, 0, p * of[i], loud[i] * d(0.75f, 1), fall[i], 0.0006f); ring(w, 0, p * of[i] * 1.004f, loud[i] * 0.4f, fall[i], 0.0006f); }
		puff(w, d, 0, 2600, 0.8f, 0.9f, 0.005f);
		level(w, 0.8f);
		break;
	}
	case Hit::Bird:
	{
		make(1.5f);
		const float p = d(2500, 3900);
		const int notes = 3 + static_cast<int>(d() * 5);
		float t = 0.02f;
		for (int i = 0; i < notes && t < 1.3f; ++i)
		{
			const float last = d(0.03f, 0.1f), turn = d(-9000, 9000) * (take % 2 ? 1.0f : 0.4f);
			ring(w, t, p * d(0.85f, 1.25f), d(0.5f, 1), last * 0.45f, last * 0.4f, turn);
			t += last + d(0.03f, 0.14f);
		}
		level(w, 0.5f);
		break;
	}
	case Hit::Owl:
		make(2.4f);
		for (int i = 0; i < 4; ++i) { const float at[] = {0.05f, 0.75f, 1.05f, 1.35f}; const float p = (i ? 350.0f : 372.0f) * (1 + 0.04f * static_cast<float>(take)); ring(w, at[i], p, 1, i % 3 ? 0.07f : 0.17f, 0.07f, -25); ring(w, at[i], p * 2, 0.12f, 0.08f, 0.07f, -50); puff(w, d, at[i], p * 1.5f, 0.6f, 0.08f, 0.1f, 0.05f); }
		level(w, 0.6f);
		break;
	case Hit::Bell:
	{
		make(7);
		const float p = 196, of[] = {0.5f, 1, 1.19f, 1.5f, 2, 2.66f, 3.01f, 4.1f, 5.4f}, loud[] = {0.7f, 0.8f, 0.55f, 0.3f, 0.9f, 0.4f, 0.35f, 0.25f, 0.15f}, fall[] = {2.2f, 1.5f, 1.2f, 0.9f, 1.0f, 0.6f, 0.5f, 0.35f, 0.2f};
		for (int i = 0; i < 9; ++i) { ring(w, 0, p * of[i], loud[i], fall[i], 0.002f); ring(w, 0, p * of[i] * 1.0025f, loud[i] * 0.6f, fall[i], 0.002f); }
		puff(w, d, 0, 1200, 0.9f, 0.5f, 0.012f);
		level(w, 0.9f);
		break;
	}
	case Hit::Bark:
	{
		make(1);
		const int times = 1 + take % 3;
		const float p = d(230, 330);
		for (int i = 0; i < times; ++i) { const float at = 0.02f + 0.3f * static_cast<float>(i); voice(w, at, at + 0.15f, p * 1.5f, p * 0.8f, 720, 1500, 1, 0.25f, d); puff(w, d, at, 1100, 0.7f, 0.25f, 0.03f, 0.01f); }
		soften(w, 3600);
		level(w, 0.8f);
		break;
	}
	case Hit::Meow:
	{
		make(0.9f);
		const float p = d(480, 620);
		voice(w, 0.02f, 0.3f, p, p * 1.35f, 800, 2100, 1, 0.01f, d);
		voice(w, 0.18f, 0.8f, p * 1.35f, p * 0.85f, 1050, 1700, 1, 0.01f, d);
		soften(w, 4000);
		level(w, 0.4f);
		break;
	}
	case Hit::Neigh:
	{
		make(1.9f);
		float at = 0.02f;
		const float p = d(620, 760);
		for (int i = 0; i < 13; ++i) { const float t = static_cast<float>(i) / 13; voice(w, at, at + 0.13f, p * (1.25f - 0.6f * t), p * (1.1f - 0.6f * t), 950, 2200, 1 - 0.55f * t, 0.12f, d); at += 0.1f + 0.035f * t; }
		soften(w, 3800);
		level(w, 0.7f);
		break;
	}
	case Hit::LightMagic:
	{
		make(3);
		const float scale[] = {1, 1.125f, 1.25f, 1.5f, 1.667f, 2, 2.25f, 2.5f, 3};
		for (int i = 0; i < 16; ++i) { const float p = 440 * scale[static_cast<int>(d() * 9) % 9]; ring(w, 0.1f + 0.07f * static_cast<float>(i) * d(0.8f, 1.2f), p * (i % 3 ? 2.0f : 1.0f), d(0.2f, 0.7f), d(0.25f, 0.6f), 0.02f); }
		ring(w, 0, 220, 0.5f, 0.9f, 0.5f);
		ring(w, 0, 331, 0.4f, 0.8f, 0.6f);
		level(w, 0.6f);
		break;
	}
	case Hit::DarkMagic:
	{
		make(3);
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i) { const float t = secs(i), swell = t < 1 ? t * t : std::exp(-(t - 1) * 2.2f); s.run(d.hiss(), 130 + 500 * swell, 0.15f); w[i] = s.band * swell * 0.6f; }
		for (const float p : {55.0f, 58.3f, 82.5f, 116.6f}) { ring(w, 0, p, 0.6f, 0.9f, 0.9f, -6); }
		for (int i = 0; i < 24; ++i) { puff(w, d, d(0.7f, 1.6f), d(1400, 3600), 0.4f, d(0.2f, 1), d(0.002f, 0.01f)); }
		level(w, 0.7f);
		break;
	}
	case Hit::Smash:
		make(0.9f);
		puff(w, d, 0, 2400, 0.9f, 1, 0.02f);
		for (int i = 0; i < 26; ++i) { const float t = d() * d() * 0.45f; ring(w, t, d(1900, 6200), d(0.1f, 0.5f) * (1 - t), d(0.012f, 0.06f), 0.0005f); }
		level(w, 0.8f);
		break;
	case Hit::Catch:
	{
		make(1.1f);
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i) { const float t = secs(i); s.run(d.hiss(), 180 + 700 * std::exp(-t * 4), 0.8f); w[i] = s.band * pluck(t, 0.12f, 0.22f); }
		soften(w, 1800);
		level(w, 0.8f);
		break;
	}
	case Hit::Hiss:
	{
		make(1.8f);
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i) { const float t = secs(i); s.run(d.hiss(), 3800, 1.1f); w[i] = s.band * pluck(t, 0.05f, 0.42f); }
		level(w, 0.5f);
		break;
	}
	case Hit::Boom:  // a cannon, and the hills answering
	{
		make(4);
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i) { const float t = secs(i); s.run(d.hiss(), 60 + 900 * std::exp(-t * 22), 0.6f); w[i] = s.band * (1.6f * pluck(t, 0.002f, 0.16f) + 0.35f * pluck(t - 0.7f, 0.1f, 0.5f) + 0.2f * pluck(t - 1.6f, 0.2f, 0.7f)); }
		ring(w, 0, 62, 0.8f, 0.2f, 0.004f, -70);
		level(w, 0.95f);
		break;
	}
	case Hit::Horn:
		make(3);
		for (int i = 0; i < 2; ++i) { const float at = i ? 0.62f : 0.04f, to = i ? 2.5f : 0.55f, p = i ? 262.0f : 196.0f; voice(w, at, to, p, p * 1.01f, 620, 1250, 1, 0.05f, d); voice(w, at, to, p * 1.006f, p, 500, 1100, 0.6f, 0.05f, d); }
		soften(w, 2400);
		level(w, 0.8f);
		break;
	case Hit::Clash:  // iron on iron, or on a shield
		make(0.7f);
		if (take % 2) { const float p = d(1250, 1900), of[] = {1, 1.52f, 2.31f, 3.07f}; for (int i = 0; i < 4; ++i) { ring(w, 0, p * of[i], d(0.3f, 0.8f), d(0.05f, 0.16f), 0.0005f); } puff(w, d, 0, 3600, 0.8f, 0.7f, 0.006f); puff(w, d, 0.02f, 4200, 0.3f, 0.25f, 0.09f, 0.03f); }
		else { ring(w, 0, d(150, 210), 1, 0.05f, 0.002f, -90); puff(w, d, 0, d(700, 1100), 0.6f, 0.9f, 0.02f); ring(w, 0.004f, d(900, 1300), 0.3f, 0.05f); }
		level(w, 0.8f);
		break;
	case Hit::Growl:  // in the chest, with the teeth shut
	{
		make(1.3f);
		const float p = d(58, 82), to = d(0.8f, 1.2f);
		voice(w, 0.03f, to, p, p * d(0.85f, 1.1f), 420, 1050, 1, 0.55f, d); voice(w, 0.03f, to, p * 1.49f, p * 1.4f, 380, 900, 0.6f, 0.6f, d);
		soften(w, 1500);
		level(w, 0.6f);
		break;
	}
	case Hit::Roar:
	{
		make(1.9f);
		const float p = d(70, 95);
		for (int i = 0; i < 3; ++i) { voice(w, 0.02f * static_cast<float>(i), d(1.2f, 1.7f), p * (1 + 0.5f * static_cast<float>(i)) * 1.3f, p * (1 + 0.5f * static_cast<float>(i)) * 0.7f, 560, 1150, 1 - 0.25f * static_cast<float>(i), 0.6f, d); }
		puff(w, d, 0, 700, 0.5f, 0.3f, 0.6f, 0.15f);
		soften(w, 2000);
		level(w, 0.85f);
		break;
	}
	case Hit::Howl:  // one begins, and another answers
	{
		make(4.2f);
		const float p = d(360, 430);
		voice(w, 0.05f, 0.7f, p * 0.72f, p, 520, 900, 0.8f, 0.05f, d); voice(w, 0.6f, 2.6f, p, p * 0.94f, 520, 900, 1, 0.05f, d);
		voice(w, 1.5f, 2.1f, p * 0.9f, p * 1.2f, 560, 950, 0.45f, 0.05f, d); voice(w, 2.0f, 3.9f, p * 1.2f, p * 1.02f, 560, 950, 0.5f, 0.05f, d);
		soften(w, 1500);
		level(w, 0.6f);
		break;
	}
	case Hit::Yelp:
	{
		make(0.6f);
		const float p = d(520, 700);
		voice(w, 0.01f, 0.2f, p * 1.3f, p * 0.7f, 900, 1700, 1, 0.3f, d); voice(w, 0.2f, 0.5f, p * 0.7f, p * 0.45f, 800, 1400, 0.5f, 0.35f, d);
		soften(w, 3200);
		level(w, 0.7f);
		break;
	}
	case Hit::Thud:  // a body, and something hard
		make(0.4f);
		ring(w, 0, d(75, 105), 1, 0.07f, 0.002f, -60); puff(w, d, 0, d(300, 500), 0.7f, 0.8f, 0.03f);
		soften(w, 1800);
		level(w, 0.85f);
		break;
	case Hit::Shout:  // many people at once, too far off for words
		make(1.8f);
		for (int i = 0; i < 9; ++i) { const float at = d(0, 0.35f), p = d(120, 260); voice(w, at, at + d(0.5f, 1.2f), p * 1.25f, p * 0.9f, d(600, 850), d(1100, 1500), d(0.4f, 1), 0.2f, d); }
		soften(w, 2000);
		level(w, 0.6f);
		break;
	default:
	{
		make(6);
		Sieve s;
		for (size_t i = 0; i < w.size(); ++i) { const float t = secs(i); s.run(d.hiss(), 70 + 260 * std::exp(-t * 1.6f), 0.5f); w[i] = s.band * (pluck(t, 0.02f, 0.5f) + 0.7f * pluck(t - 0.6f, 0.3f, 0.9f) + 0.4f * pluck(t - 1.9f, 0.5f, 1.1f)); }
		soften(w, 420);
		level(w, 0.9f);
		break;
	}
	}
	// Nothing ends with a click.
	const size_t end = std::min(w.size(), samples(0.02f));
	for (size_t i = 0; i < end; ++i) { w[w.size() - 1 - i] *= static_cast<float>(i) / static_cast<float>(end); }
	return w;
}
}  // namespace hz::noise
