#pragma once

// The shapes of people and beasts, and how their joints move.
// Plain C++ with no Unreal in it, so it can be drawn and tested on its own.
// Centimetres. X is forward, Y right, Z up. Every part is modelled around the joint it turns on.
#include <array>
#include <cstdint>
#include <vector>

namespace hz::figure
{
struct V3
{
	float x = 0, y = 0, z = 0;
	V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	V3 operator*(float k) const { return {x * k, y * k, z * k}; }
};

/** Where a part is and how it is turned: the directions of its own axes, and its joint. */
struct Joint
{
	V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at;
	V3 turn(V3 v) const { return x * v.x + y * v.y + z * v.z; }
	V3 point(V3 v) const { return at + turn(v); }
	Joint operator*(const Joint& child) const { return {turn(child.x), turn(child.y), turn(child.z), point(child.at)}; }
	/** Angles in degrees. Swing lifts whatever hangs down forwards, lean tips it to the right, twist turns it to the right. */
	static Joint make(V3 at, float swing = 0, float lean = 0, float twist = 0);
};

/** One lump of clay: a rounded rod from a to b, squeezed or widened sideways. */
struct Lump { V3 a, b; float ra = 1, rb = 1, wide = 1, tall = 1; V3 colour{1, 1, 1}; bool cut = false; };
struct Mesh { std::vector<V3> at, out, colour; std::vector<int32_t> faces; };
/** Melts the lumps into one smooth skin. Cell is how fine the skin is, blend how far lumps flow together. Front faces run clockwise. */
Mesh sculpt(const std::vector<Lump>& lumps, float cell, float blend);

// ---------------------------------------------------------------- people, 170 cm tall
enum class Bit : uint8_t { Torso, Hem, Skirt, Lap, UpperArm, Forearm, Hand, Thigh, Shin, Shoe, Head, Eyes, Hair, LongHair, Beard, Apron, Hat, Hammer, Mug, Broom, Bucket, Stool, Blanket, Far,
	LongEars, WideEars, TuftEars, Muzzle, Tusks, Snout, Crest, Tail, GreatBeard, Count };  // and what the other peoples have
constexpr int Bits = static_cast<int>(Bit::Count);
Mesh shape(Bit bit);

enum class Doing : uint8_t { Stand, Walk, Sit, Eat, Drink, Read, Lie, Hammer, Knead, Sweep, Talk, Pray, Mourn, Play, Throw, Dig, Dance, Clap, Count };

/** The bend of every joint, in degrees, and the height of the hips. Two of these can be mixed. */
struct Pose
{
	enum { HipL, HipR, KneeL, KneeR, SplayL, SplayR, ShoulderL, ShoulderR, OutL, OutR, ElbowL, ElbowR, Bend, Lean, Twist, Nod, Turn, Tilt, Recline, Drop, Count };
	std::array<float, Count> v{};
	void towards(const Pose& other, float part);
};
/** Stride counts double steps taken, time is in seconds, seed tells people apart. */
Pose pose(Doing doing, float stride, float time, float seed);
constexpr float StrideLength = 148;  // how far one double step carries a person of 170 cm
constexpr float SkirtStride = 0.62f;  // and how much shorter it is in a long skirt
/** Somebody who is fighting, with their fists or with something in the right hand. Draw and swipe run from 0 to 1, as for the beasts. */
Pose brawl(float stride, float pace, float draw, float swipe, float time, float seed, bool armed);
/** Shortens the steps to fit in a long skirt. */
void shorten(Pose& pose);

struct Body
{
	Joint torso, hips, head, upperArm[2], forearm[2], hand[2], thigh[2], shin[2], shoe[2];  // left, right
};
/** Seat is the height of whatever they sit or lie on. */
Body assemble(const Pose& pose, float seat);

/** What sets a people apart, beside a human. Ears of size zero are ordinary ears. */
struct Kin
{
	float wide = 1, head = 1;
	float longEars = 0, wideEars = 0, tuftEars = 0;
	bool muzzle = false, tusks = false, lizard = false, tail = false, beards = false;
	bool hide = false;  // skin in colours of their own
	std::array<V3, 3> hides{};
};
/** In the order of hz::Folk. */
const Kin& kin(int folk);

// ---------------------------------------------------------------- beasts, in the order of hz::Beast, and then those that live with people
inline constexpr int kSerpent = 11, kDog = 12, kCat = 13, kHorse = 14, kFalcon = 15, kBeastShapes = 16;
enum class Limb : uint8_t { Trunk, Head, Tail, Fore, ForeShin, Hind, HindShin, Wing, Count };
constexpr int Limbs = static_cast<int>(Limb::Count);
struct Frame  // where the joints of a kind of beast are
{
	float long_ = 0, shoulder = 0, hip = 0, track = 0, foreLeg = 0, foreShin = 0, hindLeg = 0, hindShin = 0;
	V3 neck, tail;
	float grazing = 0;   // how far the head goes down to the grass
	bool upright = false, wings = false;
	V3 colour;
};
const Frame& frame(int kind);
Mesh shape(int kind, Limb limb);

struct BeastBody { Joint trunk, head, tail, leg[4], shin[4], wing[2]; };  // legs: front left, front right, back left, back right
/** Pace runs from 0 standing through 1 walking to 2 at full stretch; graze and rest from 0 to 1. Ready, from 0 to 1, draws back for a blow, and swipe is the blow. */
BeastBody assemble(int kind, float stride, float pace, float graze, float rest, float time, float seed, float ready = 0, float swipe = 0);
/** Opens the folded wings and beats them, one full beat for every 1 of beat. Glide from 0 to 1 holds them still. */
void spread(BeastBody& body, int kind, float beat, float glide);
/** A saddle and its blanket, for a horse. It goes on the trunk. */
Mesh saddle(V3 cloth = {0.28f, 0.05f, 0.045f});
/** What a ridden horse wears on its head, and the reins from there to the saddle. Both move with the head. */
Mesh bridle();
Mesh reins();
/** How high the back of it is, where somebody would sit. */
float backOf(int kind);
/** How far one full cycle of the legs carries it. */
float strideOf(int kind, float pace);
}  // namespace hz::figure
