// Data model for a HORIZON settlement. Plain data; behaviour lives in Town.
#pragma once
#include "horizon/core.h"

namespace hz {

// ---------------------------------------------------------------- settlements
enum class SiteKind : uint8_t { Village, Town, City };
enum class Living : uint8_t { Market, Farming, Fishing, Mining, Logging, Herding };  // what a settlement is known for
enum class Errand : uint8_t { None, Trade, Kin, Market, Moving };                      // why someone is on the road

constexpr int32_t kPlayerSoul = 0x7fffffff;

// ---------------------------------------------------------------- goods
enum class Good : uint8_t { Grain, Flour, Bread, Vegetables, Livestock, Meat, Fish, Ale, Wood, Iron, Tools,
  Wool, Cloth, Clothes, Herbs, Medicine, Furniture, Luxury, Count };
constexpr int kGoods = static_cast<int>(Good::Count);

// ---------------------------------------------------------------- places
// The first kBizKinds place kinds are also the kinds of business.
enum class PlaceKind : uint8_t { Farm, Pasture, Mill, Bakery, Butcher, Fishery, Tavern, Woodcutter, Smithy, Mine,
  Weaver, Tailor, Carpenter, Apothecary, Store, Builder, Temple, Watch, Hall, School,
  House, Square, Field, Meadow, Graveyard, Riverbank, Woods, Gate, Count };
using BizKind = PlaceKind;
constexpr int kBizKinds = 20;
constexpr int kPlaceKinds = static_cast<int>(PlaceKind::Count);

enum class RoomKind : uint8_t { MainRoom, Kitchen, Bedroom, Landing, ShopFloor, Workshop, Storeroom, Office, Taproom,
  GuestRoom, Nave, Vestry, Cell, Classroom, Cellar, GuardRoom, Sickroom, CouncilHall, Count };
enum class FurnKind : uint8_t { Bed, DoubleBed, Table, Hearth, Shelf, Barrel, Counter, Oven, Anvil, Loom, Pew, Altar,
  Desk, Chest, Workbench, Millstone, Count };

struct Room { RoomKind kind; int8_t floor; float x, y, w, h; };            // metres, world space
struct Door { int8_t floor; float x, y; int16_t a, b; };                   // rooms a and b; b = -1 is outdoors
struct Stair { int8_t lowerFloor; float x, y; int16_t lower, upper; };     // connects two rooms
struct Furn { FurnKind kind; int16_t room; float x, y, w, h; };

struct Place {
  Id id = None;
  PlaceKind kind = PlaceKind::House;
  std::string name;
  int tx = 0, ty = 0, tw = 0, th = 0;  // footprint in tiles
  int doorX = 0, doorY = 0;            // tile just outside the door
  int8_t facing = 0;                   // 0 south, 1 west, 2 north, 3 east
  int8_t floors = 1; bool cellar = false;
  bool outdoor = false, built = true;
  float damage = 0;                    // 0 sound .. 1 ruined
  float fire = 0;                      // 0 none .. 1 fully ablaze
  Id business = None, household = None;
  bool yours = false;                  // the player owns the ground, whatever stands on it
  float grade = 1, burns = 1;          // how good a house it is, and how fast a fire takes hold
  std::vector<Room> rooms; std::vector<Door> doors; std::vector<Stair> stairs; std::vector<Furn> furniture;
  std::vector<Id> occupants;           // people here or on their way here
  bool usable() const { return built && damage < 0.5f && fire <= 0; }
};

// ---------------------------------------------------------------- people
enum Trait : uint8_t { Openness, Diligence, Sociability, Kindness, Worry, Honesty, Ambition, Courage, TraitCount };

enum class Act : uint8_t { Idle, Sleep, Eat, Work, School, Shop, Drink, Visit, Stroll, Chat, Worship, Play, Hobby,
  Chores, Childcare, RestSick, SeeHealer, Court, Mourn, Attend, SeekWork, Jail, FightFire, Steal, Away, Build, Count };

enum class Why : uint8_t { None, Night, Exhausted, Hungry, FamilySupper, Shift, PantryLow, NeedGoods, Lonely, Friend,
  Bored, Faith, Grief, Romance, Baby, Ill, Injured, Wedding, Funeral, Festival, Jobless, Desperate, Greedy, Sentence,
  Alarm, Restless, HouseWork, Lessons, Troubled, Market, Player, Naming, Cart, Kin, Meeting, Hunt, Delve, Exile, Raising, Soldiering, Trial, Count };

enum class Hobby : uint8_t { Fishing, Reading, Gardening, Fiddle, Carving, Stargazing, Dice, Sketching, Foraging, Singing, Count };
enum class Dream : uint8_t { OwnBusiness, FindLove, RaiseFamily, MasterCraft, Wealth, SeeWorld, BeRespected, QuietLife, Count };
enum class Bond : uint8_t { None, Courting, Betrothed, Married };

struct Rel {
  Id other = None;
  float affection = 0, trust = 0, respect = 0;  // -100..100
  float fear = 0, attraction = 0, familiarity = 0;  // 0..100
  float debt = 0;       // coins this person owes the other
  int32_t lastMetDay = 0;
};

enum class Ev : uint8_t { Birth, Death, Wedding, Betrothal, Courting, Breakup, Quarrel, Fight, Theft, Arrest, Gift,
  Insult, Hired, LaidOff, Quit, Opened, Closed, Arrived, Left, FellIll, Recovered, Fire, FireOut, Rescue, Festival,
  Mastery, CameOfAge, Reconciled, HarvestFailed, HouseBuilt, Elected, Inherited, Helped, Threat, DreamCameTrue, Fever,
  Repaid, HarvestGood, Freed, Caravan, Rumour,
  Joined, Defected, Alms, Feast, Bribed, Extorted, Raided, Bought, Strike, Murdered, Pact, Seized, Toppled,
  Mauled, Preyed, Trampled, Faced, Fled, Bounty, Slain,
  Delved, Vanished, Perished, Rescued, Returned,
  Wonder, Blessed, Cursed, Accused, Cleared, Banished, CameBack, Haunted, Laid,
  Settled, Evicted, Jilted, Adopted, PassedOn, LampCarried,
  Crafted, Made, Poisoned, Raised, Founded, Grew,
  Spoke, Levied, BoughtUp, Enlisted, FellInWar, HomeFromWar, WarBegan, Crowned,
  Tried, Acquitted, Hanged, Outlawed, Righted,
  Named, SwornKin, RingCracked, Won, Cheated,
  Attempted,
  Waited, TakenIn, Tamed, Bitten, Beaten,
  HostCame, GatesShut, GateOpened, TownTaken, SiegeLifted, Battled, Defended, CutDown, Quartered, StoodFast, CarriedOut, Championed, Smuggled, Buried, PeaceMade,
  SpireDark, SpireLit, GotUp, Count };

// Something that really happened (or, for Rumour, something someone made up).
struct Event {
  int32_t id = 0; Ev kind = Ev::Birth; Minute t = 0;
  Id a = None, b = None, place = None; float amount = 0;
  bool closed = false;  // the watch has dealt with it
  uint8_t weight = 0;  // 0 private .. 3 the whole town talks about it
  // News from another settlement: where it happened, its number there, and the story as it was told.
  int16_t origin = -1; int32_t originId = 0; std::string tale;
  int16_t power = -1;  // on whose behalf, as far as anyone knows
};

// What one person believes about an event. May be wrong about who did it.
struct Memory {
  int32_t event = 0; Id blamed = None; Id from = None;  // from = None means first-hand
  int32_t day = 0; float strength = 0;                  // 0..1
  float feeling = 0;                                    // -1..1
  uint8_t retellings = 0; bool firsthand = true, toldPlayer = false;
};

struct Activity {
  Act kind = Act::Idle; Why why = Why::None;
  Id place = None, who = None; Good good = Good::Bread; int32_t item = 0;
};
struct DiaryEntry { Minute t; Activity act; };
struct LifeNote { int32_t event; };

// Every people in the world. Folk is stored in saves, so new ones go last.
enum class Folk : uint8_t { Human, HalfElf, HighElf, WoodElf, DarkElf, Dwarf, Halfling, Gnome, Orc, HalfOrc, Goblin, Beastfolk, Lizardfolk, Count };

struct Person {
  Id id = None;
  std::string given, family, born;       // born: family name at birth
  bool female = false, alive = true, inTown = true, player = false;
  int32_t soul = 0;                      // the same person has the same soul in every settlement that knows them
  bool visitor = false;                  // here as a guest; they live in another settlement
  bool away = false;                     // lives here, but is on a journey
  int16_t livesIn = -1; Errand errand = Errand::None; Id host = None, lodging = None;  // for visitors
  int16_t house = -1; int32_t forebear = -1;  // family as the chronicle numbers them, and the parent only the chronicle remembers
  int16_t faction = -1; uint8_t rank = 0;    // the power they are sworn to, and how high they stand in it
  int32_t birthDay = 0, deathDay = 0;
  Id mother = None, father = None;
  Id partner = None; Bond bond = Bond::None; int32_t bondDay = 0;
  std::vector<Id> children;
  Id household = None;
  float trait[TraitCount] = {};          // -1..1
  bool likesWomen = false, likesMen = false;
  uint8_t hair = 0, build = 0; Folk folk = Folk::Human;
  int8_t crown = 0, elven = 0, concord = 0;  // -100..100: Valcourt or Ysmere, against the Union or for it, out of the Concord or in it
  uint8_t god = 0;                       // lore::God: who they pray to when nobody is listening
  Hobby hobby = Hobby::Reading; Dream dream = Dream::QuietLife; int32_t dreamDay = 0;
  float skill[kBizKinds] = {};           // 0..100

  // needs run from 0 (desperate) to 100 (satisfied)
  float food = 80, rest = 80, social = 60, joy = 60, faith = 60;
  float mood = 10, health = 100;         // mood -100..100
  float illness = 0;                     // 0 well .. 1 grave
  float injury = 0;
  int32_t pregnantUntil = 0; Id unbornFather = None;

  Id business = None; int16_t shiftStart = 0, shiftEnd = 0; int32_t jobDay = 0;
  int32_t joblessDays = 0, unhappyDays = 0, homelessDays = 0;
  float earnedToday = 0;
  int32_t jailUntilDay = 0;
  Id wantedFor = None;                   // event the watch is hunting this person for

  Activity act; Id from = None;          // current activity and where they walked from
  Minute departT = 0, arriveT = 0, endT = 0, settledT = 0;
  int32_t lastWorshipDay = -9, lastShopDay = -9, lastTavernDay = -9;

  std::vector<Rel> rels;
  std::vector<Memory> memories;
  std::vector<DiaryEntry> diary;         // recent activities, oldest first
  std::vector<LifeNote> life;            // events that shaped this person
};

struct Household {
  Id id = None, home = None; bool guest = false;  // guest: a visitor's purse, not a real household
  std::vector<Id> members;
  float coin = 0;
  float pantry[kGoods] = {};
  float clothesWear = 0, toolWear = 0, furnitureWear = 0;
};

struct Business {
  Id id = None; BizKind kind = BizKind::Farm; Id place = None, workplace = None;
  std::string name;
  Id owner = None; std::vector<Id> staff; int16_t slots = 0;
  float coin = 0, wage = 1; float stock[kGoods] = {};
  float soldToday = 0, incomeAvg = 0, hoursToday = 0;
  bool open = true, civic = false; int32_t closedDay = 0, troubledWeeks = 0;
};

enum class GatherKind : uint8_t { Wedding, Funeral, Festival, Naming, Meeting, Trial };  // Trial: a is the accused, b the victim or None, and ref the Case
struct Gathering { GatherKind kind; Id place; Minute start, end; Id a, b; bool held; int16_t power = -1; int32_t ref = -1; };

struct Weather { float temperature = 12, rain = 0, wind = 0.2f, cloud = 0.3f; bool snow = false; float dryness = 0; };

// ---------------------------------------------------------------- map
enum class Tile : uint8_t { Grass, Road, Paving, Water, Bridge, Crop, Pasture, Tree, Building, Yard, Grave, Rock, Wall };
constexpr float kTile = 2.0f;  // metres

struct TownMap {
  int w = 0, h = 0;
  std::vector<Tile> tiles;
  Tile at(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? Tile::Water : tiles[static_cast<size_t>(y * w + x)]; }
  void set(int x, int y, Tile t) { if (x >= 0 && y >= 0 && x < w && y < h) tiles[static_cast<size_t>(y * w + x)] = t; }
};

}  // namespace hz
