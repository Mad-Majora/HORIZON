#pragma once

// An army outside a town: what its soldiers carry, how they camp, march, stand in line and fight, and the gates that are shut against them.
// Plain C++ with no Unreal in it, so it can be drawn and tested on its own.
// Shapes that people wear and carry are in centimetres, like the people. Everything else is in metres.
#include "HorizonCountry.h"
#include "HorizonFigure.h"

#include <cstdint>
#include <string>
#include <vector>

namespace hz::host
{
using figure::Mesh;
using figure::V3;

enum class Kit : uint8_t { Helm, Shield, Spear, Bow, Sword, Pole, Flag, Arrow, Staff, Axe, Fist, OtherFist, Sleeve, Count };
constexpr int Kits = static_cast<int>(Kit::Count);
/** White takes the colour of the army. Weapons stand along Z with the hand at the origin. A flag is one strip of cloth along X from its hinge, FlagWide long. */
Mesh kit(Kit which);
/** The player's own hands, and what is in them, from where the eye is: X ahead, Y to the right, Z up, in centimetres. */
enum class Grip : uint8_t { Fists, Knife, Sword, Axe, Staff, Bow, SpearAndShield };
struct Held { Kit kit; figure::Joint at; };
/** Swing goes to 1 when the blow lands, across to 1 when it is held to keep something off, drawn to 1 when the string is back, and is below 0 with no arrow on it. */
std::vector<Held> hands(Grip grip, float swing, float across, float drawn, float sway);
constexpr float FlagWide = 46, FlagHigh = 205;  // strips to a flag: 3

enum class Gear : uint8_t { Tent, Pavilion, Fire, Cannon, Cart, Stakes, Ladder, Shroud, Mound, Count };
constexpr int Gears = static_cast<int>(Gear::Count);
/** In centimetres too, standing on the ground and looking along X. A ladder leans on a wall ahead of it. */
Mesh gear(Gear which);

enum class Arm : uint8_t { Spear, Bow, Captain };
enum class Way : uint8_t { Stand, Guard, March, Run, Sit, Eat, Talk, Strike, Shoot, Climb, Cheer, Fallen, Gone };
/** Somebody in the army. Yaw is in radians. Up is how far above the ground they are. */
struct Soldier { float x = 0, y = 0, up = 0, yaw = 0; Arm arm = Arm::Spear; Way way = Way::Stand; bool rides = false; };
struct Thing { Gear what = Gear::Tent; float x = 0, y = 0, turn = 0; };

/** How they hold themselves. Stride counts double steps, as for anybody. */
figure::Pose pose(Way way, Arm arm, float stride, float time, float seed);
/** Where the weapon, the shield and the bow are in the hands of this body. */
figure::Joint weapon(const figure::Body& body, Way way, Arm arm);
figure::Joint shield(const figure::Body& body, Way way);

/** Open ground near a settlement where armies meet. The line between them runs across, and each has its camp behind it. */
struct Field
{
	float x = 0, y = 0, turn = 0;    // from the first army's side towards the second's
	float campX[2] = {}, campY[2] = {}, gaze[2] = {};  // gaze: which way each camp looks
	float townX = 0, townY = 0;      // the nearest edge of the settlement
};
constexpr float Apart = 36;  // from the middle of the field to each line before they move
Field field(const Country& country, int settlement);

/** Everything that stands in a camp, about its middle and looking along X. */
std::vector<Thing> camp(int men, int guns, bool siege, uint32_t seed);
/** One of the people in it. Cheer is 0 to 1. Some are asleep at night, and out of sight. */
Soldier camper(int who, int men, float hour, float cheer, uint32_t seed);

/** How many walk beside each other on the road, and how far apart the rows are. */
constexpr int Abreast = 3;
constexpr float RowGap = 1.7f;

/** A battle in the open, or over a wall. Minutes are the simulation's, counted from ten in the morning. */
struct Battle
{
	int men[2] = {100, 100};
	int won = 0;              // which side
	bool storm = false;       // side `comes` against a wall
	int comes = 0;
	uint32_t seed = 1;
	float pace = 5;           // real seconds to a minute
	// Where the horses of each side are aimed, in the field's own measure. Without a mark they go for the end of the other line.
	bool marked[2] = {};
	float markX[2] = {}, markY[2] = {};
};
/** What there is to talk about with somebody in an army. */
struct Mood
{
	bool captain = false, bow = false, siege = false, hungry = false, night = false, road = false, gate = false;
	int fight = 0;            // 1: a battle in the open is coming. 2: one over the wall
	int oath = 0;             // whose coat the player wears. 1: the same. 2: the other one
	float cheer = 0.6f;       // 0 to 1
};
/** Something one of them says to the player. Turn goes up each time the same one is asked. */
std::string word(const Mood& mood, uint32_t who, int turn);
/** In the middle of a battle, and from somebody who has been helped up. */
std::string shout(uint32_t who, int turn);
std::string thanks(uint32_t who, bool foe);

constexpr float FormsUp = -40, Meets = 5, Breaks = 24, Over = 48;
/** How many of a side fight on horseback. Three times in a battle they ride out from the end of their line, through the other one, and back. */
constexpr int horsemen(int men) { return men < 48 ? 0 : men / 14 < 10 ? men / 14 : 10; }
constexpr float Charges[] = {7, 12.7f, 18.4f}, ChargeTakes = 4.8f, ChargeTrails = 0.4f;  // trails: how much later the last of them is home
/** Which charge is under way, and below zero between them. */
constexpr int charging(float minute) { for (int i = 0; i < 3; ++i) { if (minute >= Charges[i] && minute < Charges[i] + ChargeTakes + ChargeTrails) { return i; } } return -1; }
/** Where one of them is, measured from the middle of the field along and across its turn. */
Soldier fighter(const Battle& battle, int side, int who, float minute);

/** A spot at the foot of a town's wall, and the way out from it, in the town's own metres. */
struct Foot { float x = 0, y = 0, outX = 0, outY = 0; };
/** Where the ladders go up: on the side nearest this point, which is in the town's own metres. Town walls hold people at WallTop. */
std::vector<Foot> ladders(const TownMap& map, bool city, float nearX, float nearY, int most);
constexpr float WallTop = 4.75f, FenceTop = 2.2f;
/** Somebody going up ladder who % ladders, in the same measure as Foot. From is where they start. */
Soldier climber(const Battle& battle, const std::vector<Foot>& feet, int who, float fromX, float fromY, float top, float minute);
/** Somebody of the town, up there. */
Soldier keeper(const Battle& battle, const std::vector<Foot>& feet, int who, float top, float minute);

/** Where a road goes through the wall or the fence. Wide is the opening. */
struct Gate { float x = 0, y = 0, outX = 0, outY = 0, wide = 4; };
std::vector<Gate> gates(const TownMap& map, bool city);
/** Posts and a walk above, and the doors: folded back against the posts, or shut with only a small door left open in them. */
Mesh gatehouse(const Gate& gate);
Mesh doors(const Gate& gate, bool shut);
/** What the shut doors leave to bump into: middles and half sizes, with the small door left open. */
struct Block { V3 middle, half; };
std::vector<Block> blocks(const Gate& gate, bool shut);
/** The fence of sharpened logs about a town too small for a stone wall, one stretch of its border at a time. */
Mesh fence(const TownMap& map, int x, int y, int w, int h);
std::vector<Block> fenceBlocks(const TownMap& map);
}  // namespace hz::host
