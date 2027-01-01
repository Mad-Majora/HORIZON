// What things are made of, and what happens when somebody works on them. There is no list of recipes. Every
// material has properties, every action changes them, and the name of whatever comes out is decided last.
#pragma once
#include "horizon/types.h"

namespace hz {

enum class Stuff : uint8_t {
  Water, Barley, Turnip, Apple, Berries, Nuts, Honey, Milk, Egg, Meat, Fat, Fish, Mussels, Mushroom, Redcap, Salt,
  Thyme, Mint, Nettle, Yarrow, Willow, Poppy, Nightshade, Madder, Woad, Weld,
  Oak, Pine, Yew, Reed, Flax, Wool, Hide, Feather, Bone, Antler, Resin, Beeswax,
  Clay, Sand, Flint, Stone, Chalk, Coal, Charcoal, Ash, IronOre, CopperOre, TinOre, SilverOre,
  StarIron, WoodAgate, RainbowSalt, OldAmber, GreatBone, FallsMoss, SeaSilk, HornCrystal,   // each found at one kind of landmark and nowhere else
  Count };
constexpr int kStuffs = static_cast<int>(Stuff::Count);
constexpr bool rareStuff(Stuff s) { return s >= Stuff::StarIron && s < Stuff::Count; }

struct Matter {                    // 0..1 unless it says otherwise
  float hard = 0, tough = 0, burn = 0;
  float melt = 0;                  // degrees; 0 when no fire here will do it
  float metal = 0, sweet = 0, salt = 0, sour = 0, bitter = 0, savour = 0, nourish = 0, water = 0;
  float heal = 0, calm = 0, venom = 0, tame = 0;   // tame: how much of the poison cooking takes out
  float raw = 0;                   // how unpleasant it is uncooked
  float scent = 0, fibre = 0, stick = 0, tan = 0, dye = 0, lustre = 0;
  float keep = 9999;               // days before it spoils
  float worth = 1;                 // coins for one measure
  float strong = 0;                // drink
  uint32_t colour = 0x888888;
};
const Matter& matterOf(Stuff s);
const char* stuffName(Stuff s);    // "willow bark"

enum class Form : uint8_t { Raw, Pieces, Powder, Paste, Liquid, Cooked, Loaf, Bar, Glass, Thread, Cloth,   // still a material
  Knife, Sword, Axe, Pot, Ring, Plate, Spoon, Bowl, Figure, Haft, Bow, Beads, Jar, Candle, Cloak, Shirt, Boots, Flute, Count };
constexpr bool finished(Form f) { return f >= Form::Knife; }
constexpr bool wielded(Form f) { return f == Form::Knife || f == Form::Sword || f == Form::Axe || f == Form::Bow; }
constexpr bool worn(Form f) { return f == Form::Plate || f == Form::Cloak || f == Form::Shirt || f == Form::Boots; }
const char* formName(Form f);

enum class Verb : uint8_t { Cut, Grind, Mix, Shape, Carve, Boil, Bake, Dry, Keep, Smelt, Hammer, Quench, Sharpen, Spin, Weave, Sew, Join, Polish, Count };
constexpr int kVerbs = static_cast<int>(Verb::Count);
const char* verbName(Verb v);
enum class Heat : uint8_t { Gentle, Steady, Fierce };

struct Part { Stuff stuff = Stuff::Water; float share = 1; };
struct Thing {
  int32_t id = 0; Form form = Form::Raw; std::vector<Part> parts{};
  int32_t count = 1;               // how many alike
  float size = 1;                  // measures in each
  float cooked = 0, burnt = 0, dry = 0, work = 0, edge = 0, temper = 0, polish = 0, fired = 0;
  int32_t made = 0, kept = -1;     // days: when it was picked or made, and when it was put away to ferment
  int32_t tint = -1;               // a dye, as 0xrrggbb
  bool hafted = false, strung = false, leather = false;
  int8_t charm = -1; uint8_t charmed = 0;   // a school of magic bound into it, and how strongly, 0..100
  std::string name{}, how{};       // the name its maker gave it, if any; and what was done, in order
};
Matter matterOf(const Thing& t, int32_t today);      // everything that was done to it taken into account
float rot(const Thing& t, int32_t today);            // 1 when it has just gone off
std::string thingName(const Thing& t, int32_t today);
std::string thingText(const Thing& t, int32_t today);// what a careful person can tell by looking, tasting and tapping
uint32_t thingColour(const Thing& t, int32_t today);

float tasteOf(const Thing& t, int32_t today);        // -1..1
bool edible(const Thing& t);                         // whether anybody would put it in their mouth
float weaponOf(const Thing& t, int32_t today);       // 0 a stick .. about 1.3
float guardOf(const Thing& t, int32_t today);        // 0..1
float beautyOf(const Thing& t, int32_t today);       // 0..1
float worthOf(const Thing& t, int32_t today);        // coins, for all of one

const std::vector<Form>& shapesFor(Verb v);          // what this can be asked to make; empty when there is nothing to choose
BizKind craftOf(Verb v, const std::vector<Thing>& in);  // whose trade it is, and so whose skill counts

struct Made { bool ok = false, flare = false; Thing thing; std::string text; int minutes = 10; };
// Uses up one of each thing given. When it is not ok nothing is used up. luck is 0..1 and skill 0..100.
Made workOn(Verb v, const std::vector<Thing>& in, Form shape, Heat heat, float skill, float luck, int32_t today);

struct Kept { int32_t soul = -1; std::string what; int32_t day = 0; float liked = 0; };
struct Discovery { std::string name, how; int32_t times = 0; };
struct Sale { int16_t town = 0; Id business = None; int32_t day = 0; float full = 0; };  // how much of your work a shop is still sitting on
struct Craft {
  std::vector<Thing> things; int32_t next = 1; uint64_t dice = 1;
  int32_t wield = -1, wear = -1; float forage = 5;
  std::vector<Discovery> book;                       // everything they have worked out how to make
  std::vector<Kept> kept;                            // what people were given, and what they made of it
  std::vector<int32_t> picked;                       // the day each landmark was last picked over, or -1
  std::vector<Sale> sales; int32_t praised = -999;
  const Thing* find(int32_t id) const { for (const Thing& t : things) if (t.id == id) return &t; return nullptr; }
};

enum class Ground : uint8_t { Fields, Woods, Water, Hills, Count };
struct Growing { Stuff stuff; float plenty; };       // 0..1
struct Offer { Stuff stuff; float price; };

}  // namespace hz
