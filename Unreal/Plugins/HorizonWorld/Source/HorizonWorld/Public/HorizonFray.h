#pragma once

// How animals fight somebody who stands in front of them, moment by moment.
// Plain C++ with no Unreal in it, so it can be played out and tested on its own.
// Metres, seconds and degrees. X and Y are across the land, and yaw turns from X towards Y.
#include <cstdint>
#include <functional>
#include <vector>

namespace hz::fray
{
/** What lives in the old places, after the kinds of hz::Beast and in the order of hz::HauntKind. */
inline constexpr int kRats = 12, kBats = 13, kSpiders = 14, kDead = 15, kKeeper = 16;
/** And people: somebody with their fists up, and somebody with a stick who wants money. */
inline constexpr int kFists = 17, kToughs = 18, kKinds = 19;
/** How one kind goes about it. In the order of hz::Beast, and then the above. */
struct Temper
{
	float life = 1;      // in blows with a plain stick
	float speed = 3;     // at a walk or a trot, in metres a second
	float hurry = 7;     // at full stretch
	float ring = 4;      // how far off they circle
	float near = 2.6f;   // from here they draw back for a blow
	float reach = 1.6f;  // and this far it lands
	float draw = 0.6f;   // the warning
	float spring = 0.35f, leap = 2;  // how long the blow takes, and how far it carries them
	float rest = 1.2f;   // afterwards, when they are open
	float power = 0.08f; // what it does to somebody with nothing between them and it
	float bulk = 0.4f, tall = 0.5f;  // how wide, and how high its middle is
	float nerve = 0.5f;  // the share of them, or of one, that has to be lost before the rest run
	float gives = 45;    // when the player is this far off, they let them go
	float hide = 1;      // what is left of an arrow
	int atOnce = 1;
	float parry = 0;     // how often they get an arm or a stick in the way, unless they are busy with a blow of their own
	float high = 7;      // where those that fly stay, above the ground
	bool den = false;    // small things, that have a hole to go to
	bool shy = false, charges = false, flies = false, swims = false;
};
const Temper& temper(int kind);

enum class Mood : uint8_t { Come, Circle, Close, Draw, Spring, Rest, Flee, Eat, Down, Gone };
enum class End : uint8_t { None, Won, Left };  // beaten or driven off, or they lost interest

struct Animal
{
	float x = 0, y = 0, yaw = 0, up = 0;
	float life = 1, speed = 0;
	Mood mood = Mood::Come;
	float t = 0;         // how long they have been at it
	float wait = 0, side = 1, goX = 1, goY = 0, from = 0;
	float sore = 9;      // since they were last hit
	float pain = 0;      // since they last staggered
	int at = -1;         // whom it is after: one of the others, or -1 for the player
	bool landed = false, parried = false;  // parried: the last blow at them did little
	bool up_() const { return mood != Mood::Down && mood != Mood::Gone; }
};

/** Something lands on the player, or on somebody who is with them. */
struct Blow { int by = 0; float power = 0, fromX = 0, fromY = 0; bool heavy = false; int at = -1; };  // at: one of the others, or -1 for the player
/** Somebody who fights on the player's side. */
struct Other { float x = 0, y = 0; bool up = true; };

class Fray
{
public:
	/** Where an animal of this kind can put its feet. */
	using Ground = std::function<bool(float x, float y)>;

	Fray() = default;
	Fray(int kind, uint32_t seed);
	int add(float x, float y, float yaw);
	/** Raised is how far the player's feet are above the ground there. Returns what landed on them. */
	std::vector<Blow> step(float dt, float px, float py, float raised, const Ground& open);
	/** The player hits one of them. True when it goes down. */
	bool hit(int who, float force, bool arrow);
	/** They would rather eat than fight. */
	void feast();
	void scatter();
	/** They all stop where they are, and wait this long before they begin. */
	void hold(float seconds);
	/** They come up and stand around the player, and talk this long first, unless they are hit. */
	void parley(float seconds) { calm_ = seconds; talks_ = true; }
	/** Whether they are still at the talking. */
	bool parleying() const { return talks_ && calm_ > 0; }

	int kind() const { return kind_; }
	End end() const { return end_; }
	int felled() const { return felled_; }
	int standing() const;
	/** 0 to 1 while one of them is drawing back, and below zero otherwise. */
	float warning() const;
	std::vector<Animal> all;
	/** Whoever is with the player. Kept up to date by whoever runs the fight. */
	std::vector<Other> others;

private:
	int kind_ = 5, felled_ = 0;
	uint32_t dice_ = 1;
	float calm_ = 0.8f, away_ = 0, far_ = 0;
	bool met_ = false, talks_ = false;
	End end_ = End::None;

	float dice(float a, float b);
	void move(Animal& a, float dx, float dy, float speed, float dt, const Ground& open);
	void face(Animal& a, float dx, float dy, float dt, float quick);
	void become(Animal& a, Mood mood, float wait = 0);
	void choose(Animal& a, float px, float py, bool reachable);
};
}  // namespace hz::fray
