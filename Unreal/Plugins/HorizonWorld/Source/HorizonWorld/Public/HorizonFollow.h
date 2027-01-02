#pragma once

// How people who come along with the player keep up with them, and what they do in a fight.
// Plain C++ with no Unreal in it, so it can be played out and tested on its own.
// Metres, seconds and degrees. X and Y are across the land, and yaw turns from X towards Y.
#include <cstdint>
#include <functional>
#include <vector>

namespace hz::follow
{
/** Something to be fought. */
struct Foe { float x = 0, y = 0, up = 0, bulk = 0.4f; bool stands = true; };
/** One of them has landed a blow. */
struct Hit { int by = 0, on = 0; float force = 0; };

enum class Doing : uint8_t { Follow, Close, Draw, Swing, Rest, Down };

struct Member
{
	int id = -1;
	float mettle = 1;    // as hz::Region::mettle() has it
	float hurt = 0;      // 0..1
	float x = 0, y = 0, z = 0, yaw = 0, speed = 0;
	Doing doing = Doing::Follow;
	float t = 0, wait = 0;
	int foe = -1;
	float gone = 0;      // how far along the player's way they are
	float side = 0.6f;   // and how far to the left of it they like to walk
	float draw = 0, swipe = 0;  // 0..1, for whoever draws them
	float stuck = 0;     // how long they have been getting nowhere
	float sore = 9;      // since they were last hit
	bool up() const { return doing != Doing::Down; }
};

class Band
{
public:
	/** Whether somebody can stand there, and how high the ground is, given about how high it should be. */
	using Ground = std::function<bool(float x, float y, float near, float& z)>;

	/** Where the player is standing. Called every frame, whether anybody is with them or not. */
	void lead(float x, float y, float z);
	/** They come up from behind, one after another. */
	void join(int id, float mettle, float hurt);
	void leave(int id);
	/** Foes keep their places in the list from one frame to the next. */
	std::vector<Hit> step(float dt, const std::vector<Foe>& foes, const Ground& ground);
	/** Something has landed on one of them. */
	void struck(int who, float hurt);
	void clear() { all.clear(); }
	/** Puts them around a spot at once. */
	void place(float x, float y, float z, float yaw, const Ground& ground);

	std::vector<Member> all;

private:
	struct Crumb { float x, y, z, d; bool leap; };
	std::vector<Crumb> way_;  // where the player has walked, oldest first
	uint32_t dice_ = 77;

	float dice(float a, float b);
	Crumb at(float d) const;
	/** Somewhere to stand about there, where there is room, and nobody who came before them is standing. */
	void beside(size_t i, float x, float y, float z, float away, const Ground& ground);
	void walk(Member& m, float x, float y, float speed, float dt, const Ground& ground);
};
}  // namespace hz::follow
