// One settlement and everyone in it. Fully deterministic for a given seed and
// sequence of player commands. Towns share nothing; a Region carries people,
// goods and news between them.
#pragma once
#include "horizon/folk.h"
#include "horizon/strife.h"
#include "horizon/justice.h"
#include "horizon/custom.h"
#include "horizon/guild.h"
#include "horizon/kept.h"
#include "horizon/campaign.h"
#include "horizon/world.h"
#include "horizon/deep.h"
#include "horizon/history.h"
#include "horizon/magic.h"
#include "horizon/near.h"
#include "horizon/quest.h"
#include "horizon/omen.h"
#include "horizon/landmark.h"
#include "horizon/matter.h"
#include "horizon/house.h"
#include "horizon/own.h"
#include "horizon/power.h"
#include "horizon/types.h"
#include "horizon/wild.h"
#include <unordered_map>

namespace hz {

struct TownConfig { uint64_t seed = 1; int population = 330; int startYear = lore::kYear;
  SiteKind kind = SiteKind::Town; Living living = Living::Market; std::string name;  // an empty name is chosen from the seed
  int index = 0; bool inRegion = false;
  bool aging = true;  // chosen when a world is created; when off, adults stay the age they are and children still grow up
  float walkMetresPerMinute = 75;  // ground a walker covers in one simulated minute; lower it when days pass faster than real time, so people do not appear to run (1.4 m/s at 0.2 simulated minutes a second is 7)
  bool empty = false;             // nobody and nothing there yet: a place about to be founded
  const History* past = nullptr;  // what came before, if anybody wrote it down
};

struct PersonView { Vec2 pos; int8_t floor; bool walking, indoors; };  // metres

enum class Topic : uint8_t { Greeting, Self, Work, Family, Feelings, News, Dream, About, Town, Farewell, Past, Power, Wilds, Depths, Magic, Sights, Tastes, Faith, Crown, Peoples, Law, Customs, Hands, Pets };  // for Past, `about` counts how many old stories they have already told
enum class Deed : uint8_t { Chat, Compliment, Joke, Insult, Gift, Flirt, HelpWork, Threaten, Fight, Rumour, Steal, AskWork, Apologise };

struct DeedResult { bool ok = false; std::string text; };

struct TownStats {
  int population = 0, children = 0, employed = 0, jobless = 0, sick = 0, jailed = 0, homeless = 0;
  int births = 0, deaths = 0, weddings = 0, arrivals = 0, departures = 0, thefts = 0;
  int visitors = 0, away = 0;
  float avgMood = 0, coin = 0, foodDays = 0, medianCoin = 0; float avgFood = 0;
};

class Region;
constexpr Id kOutsider = -3;  // describe() for the ears of someone from elsewhere

class Town {
  friend class Region; friend struct Intrigue; friend struct Wildlife; friend struct Delving; friend struct Weave; friend struct Casting; friend struct Herald; friend struct Court; friend struct Revel; friend struct Broker; friend struct Keeper; friend struct Marshal; friend struct Confidant; friend struct Lamplighter; friend struct Houndsman;
 public:
  explicit Town(const TownConfig& cfg);
  Town() = default;  // empty; only useful as a target for load()

  // --- time
  void advance(int minutes);
  Minute now() const { return now_; }
  int today() const { return static_cast<int>(now_ / kDay); }

  // --- state, read-only
  const std::string& name() const { return name_; }
  SiteKind kind() const { return kind_; }
  Living living() const { return living_; }
  const TownMap& map() const { return map_; }
  const std::deque<Person>& people() const { return people_; }
  const std::deque<Place>& places() const { return places_; }
  const std::deque<Household>& households() const { return households_; }
  const std::deque<Business>& businesses() const { return businesses_; }
  const std::vector<Event>& events() const { return events_; }
  const std::vector<Gathering>& gatherings() const { return gatherings_; }
  const Weather& weather() const { return weather_; }
  const Event* findEvent(int32_t id) const;
  float price(Good g) const { return price_[static_cast<int>(g)]; }
  float treasury() const { return treasury_; }
  float opinion(int power) const { return power >= 0 && power < static_cast<int>(view_.size()) ? view_[static_cast<size_t>(power)] : 0; }  // what people here think of a power, -100..100
  float laid() const { return laid_; }                  // hours put into what is being raised, since they were last counted
  Id mayor() const { return mayor_; }
  int age(const Person& p) const { return ageOn(p, today()); }
  const Rel* findRel(Id a, Id b) const;
  TownStats stats() const;
  PersonView view(Id person, double t) const;         // where to draw someone at time t
  std::vector<Vec2> route(Id fromPlace, Id toPlace) const;  // door to door, metres
  int travelMinutes(Id fromPlace, Id toPlace) const;   // how long it takes on foot, at this town's walking speed
  float walkMetresPerMinute() const { return pace_; }
  void setWalkMetresPerMinute(float metres);           // 4 to 200; anyone already on their way arrives when they meant to
  uint64_t hash() const;                               // fingerprint of the whole state

  // --- words, all derived from state
  std::string fullName(Id p) const;
  int trueAge(const Person& p) const;          // years since they were born; age() is how old that makes them
  std::string folkTalk(const Person& p) const;
  void setPlayerFolk(Folk f);
  std::string birthName(Id p) const;
  std::string jobTitle(const Person& p) const;
  std::string activityText(const Person& p) const;     // "Kneading the morning dough"
  std::string reasonText(const Person& p) const;       // why they chose it
  std::string activityLine(const Activity& a, const Person& p) const;
  std::string personality(const Person& p) const;
  std::string moodText(const Person& p) const;
  std::string relationText(Id a, Id b) const;          // "old friend", "sister", "rival"
  std::string describe(const Event& e, Id blamed = -2, Id reader = None) const;
  int patron() const;                      // the deity the temple here leans towards
  int shownGod(const Person& p) const;     // who they say they pray to, which for a tither is not who they pray to
  std::string faithTalk(const Person& p, bool trusted) const;
  std::string strifeTalk(const Person& p) const;
  std::string lawTalk(const Person& p) const;
  std::string customTalk(const Person& p) const;  // custom.cpp
  std::string handTalk(const Person& p, bool trusted) const;  // guild.cpp
  std::string petTalk(const Person& p) const;  // kept.cpp
  std::string warTalk(const Person& p) const;  // campaign.cpp
  std::string originTalk(const Person& p) const;  // what people make of how the player turned up, or empty. origin.cpp
  std::string nearTalk(const Person& p) const;   // what is between them and the player: an invitation, a promise, something repeated. near.cpp
  std::string spireTalk(const Person& p) const;  // the night the Spire went out, and what it took. quest.cpp
  std::string backTalk(const Person& p) const;   // what people say to somebody who died and got up again. own.cpp
  std::string dogTalk(const Person& p) const;    // what people say about a black dog. omen.cpp
  std::string quirk(const Person& p, int which) const;  // a habit of theirs, 0 or 1; children have one. near.cpp
  bool windowLamp(Id home) const;          // a lamp burns in the window for the first nine nights of a child's life
  std::string say(Id speaker, Topic topic, Id about = None) const;  // to the player

  // --- the player, who is a citizen under the same rules
  Id addPlayer(const std::string& given, const std::string& family, bool quiet = false);  // quiet: nobody takes them for a new arrival
  void renamePlayer(const std::string& given, const std::string& family);
  Id player() const { return player_; }
  DeedResult approach(Id target);                      // walk over; time passes
  DeedResult goTo(Id place);
  // For a game that moves the player itself. Puts them in a place at once: no time passes and nobody is disturbed.
  // From then on whoever they speak to is taken to be right in front of them, even somebody walking past, so
  // approach() takes no time. Saved, and carried along to the next town. placePlayer(None) goes back to walking.
  bool placePlayer(Id place);
  bool playerIsPlaced() const { return placed_; }
  DeedResult deed(Deed d, Id target, Id about = None, int amount = 0);
  int storiesKnown(const Person& p) const;
  bool outcast() const;
  float warded(Id place) const;                // 0..1: how well a place is protected by magic
  Id manaWarden() const;                       // who measures the Mana here and chalks it up in the square                                // the town has driven the player out, and will not speak to them
  std::vector<int32_t> ancestors(const Person& p) const;  // nearest first; -1 for those who are people on record here
  std::string talk(Id target, Topic topic, Id about = None);  // conversation that both remember

  // A home, a trade and a family. own.cpp
  const Hearth& hearth() const { return hearth_; }
  Id playerHome() const;
  float homePrice(Id place) const;
  float homeRent(Id place) const;                      // a week
  std::string whyNoHome(Id place, bool buy) const;     // or empty, when it can be done
  DeedResult takeHome(Id place, bool buy);             // in a region use Region::takeHome, which knows about the other towns
  DeedResult leaveHome();
  DeedResult sleepAtHome();                            // until seven in the morning
  DeedResult workShift();                              // four hours
  std::string workRefusal() const;                     // why they could not start work now, or empty
  // One piece of work that the game let the player do themselves, with care from 0 (botched) to 1 (perfect). They must be standing at
  // Business::place or Business::workplace, and stay there. Eight hours a day, pieces and shifts together.
  DeedResult workByHand(int minutes, float care);
  DeedResult quitWork();
  void setRegularHours(bool on) { hearth_.regular = on; }  // go in every day without being told
  float shopPrice(Id business) const;
  Id playerShop() const;                               // the business they own, or None
  DeedResult buyShop(Id business);
  DeedResult shopMoney(int amount);                    // into the strongbox, or out of it when negative
  DeedResult offerWork(Id who);
  DeedResult dismiss(Id who);
  DeedResult suit(Suit what, Id who);                  // in a region use Region::suit
  void setHopes(bool on) { hearth_.hopes = on; }       // whether a child would be welcome
  DeedResult adopt();
  bool playersChild(Id who) const;
  bool nameChild(Id who, const std::string& given);    // in their first year
  DeedResult teach(Id who);
  float delight(const Person& p, const Thing& t, std::string* why = nullptr) const;  // how pleased they would be with it, -1..1. craft.cpp

  // --- outside forces
  void igniteBuilding(Id place, Id culprit = None);
  void failHarvest(float left = 0.12f);  // how much of a normal harvest is left
  void startFever();

  // --- persistence
  std::vector<uint8_t> save() const;
  bool load(const std::vector<uint8_t>& bytes);

 private:
  struct Choice { Activity act; int minutes = 30; float score = -1e9f; };
  struct Impact { float moral, harm, gravity; };

  // layout.cpp
  void buildMap(int population);
  void buildInterior(Place& pl, Rng& rng, const Plan* plan = nullptr);
  Id addPlace(PlaceKind k, int tx, int ty, int tw, int th, int facing, Rng& rng);
  void buildRoutes();
  void routeFor(size_t place, const std::vector<uint8_t>& cost);
  // population.cpp
  void populate(int population);
  Id openBusiness(Id place);                           // in a building that has just gone up; returns whoever takes it on
  Person& newPerson(bool female, int birthDay, const std::string& family, Folk folk = Folk::Human);
  Folk pickFolk(Rng& r) const; Folk matchFolk(Folk f, Rng& r) const;
  std::string childFamily(Folk f, bool female, const Person& mum, const Person* dad);
  float folkWarmth(const Person& a, const Person& b) const;
  void inheritTraits(Person& child, const Person* m, const Person* f);
  Id newHousehold(Id home, float coin);
  void joinHousehold(Id person, Id household);
  void seedRelationships();
  Id findHome(int size) const;
  void chooseDream(Person& p);
  // mind.cpp
  void wake(Id id);
  void settle(Person& p);
  void decide(Person& p);
  void begin(Person& p, const Activity& a, int minutes);
  void interrupt(Person& p, int delay = 1);
  void scheduleWake(Person& p, Minute t);
  void finishActivity(Person& p, int minutes);
  void bedtime(const Person& p, int& bed, int& up) const;
  float computeMood(const Person& p) const;
  bool present(const Person& p, Id place) const { return p.alive && p.inTown && p.act.place == place && p.arriveT <= now_; }
  bool asleep(const Person& p) const { return p.act.kind == Act::Sleep && p.arriveT <= now_; }  // and not still on the way to bed
  bool awakeHere(const Person& p, Id place) const { return present(p, place) && p.act.kind != Act::Sleep; }
  Id findPlace(PlaceKind k, Id near) const;
  Id meetingPlace(PlaceKind k) const { const Id p = findPlace(k, None); return p >= 0 ? p : findPlace(PlaceKind::Square, None); }  // out in the open until there is one
  // social.cpp
  Rel& rel(Id a, Id b);
  float compat(const Person& a, const Person& b) const;
  int newsFor(const Person& p) const;                  // index of the memory most worth telling the player, or -1
  bool related(const Person& a, const Person& b) const;
  bool attractedTo(const Person& a, const Person& b) const;
  void mingle(Person& p, int minutes);
  void converse(Person& a, Person& b);
  void gossip(Person& a, Person& b);
  int32_t happen(Ev k, Id a, Id b, Id place, float amount, int weight);
  void learn(Person& p, int32_t event, Id blamed, Id from, int retellings, float strength);
  void witness(int32_t event, Id place);
  Impact impactOf(Ev k) const;
  void feel(Person& p, const Event& e, Id blamed, float strength, bool firsthand, float& feeling);
  void noteLife(Id person, int32_t event);
  void startCourting(Person& a, Person& b);
  void endBond(Person& a, bool died);
  void brawl(Person& a, Person& b);
  // economy.cpp
  void setupBusiness(Id place);
  void restock();
  void updatePrices();
  void caravan();
  void manageBusinesses();
  void hire(Id person, Id business);
  void leaveJob(Id person, Ev how);
  void setShift(Person& p, const Business& b);
  void workHours(Person& p, float hours);
  bool buyFor(Household& h, Good g, float qty);
  float rations(const Household& h) const;
  float consumeFood(Household& h, float need);
  void dailyHouseholds();
  void closeBusiness(Business& b);
  Id findSeller(Good g, Id near) const;
  bool makes(const Business& b, Good g) const;         // sells it as its own trade
  bool uses(const Business& b, Good g) const;          // needs it for its work
  // life.cpp
  void midnight();
  void rollWeather();
  void dailyPerson(Person& p);
  void die(Person& p);
  void giveBirth(Person& p);
  void wed(Person& a, Person& b);
  void moveOut(Person& p);
  void immigrate(int count);
  void emigrate(Id household);
  void election();
  void holdGatherings();
  void weeklyLife();
  void checkDream(Person& p);
  void rehome(Household& h);
  void pruneEvents();
  void leaveTown(Id household, const std::string& to);
  void adoptOrphans(Household& h);
  void pickHeir(Business& b, const Person& late);
  // trouble.cpp
  void commitTheft(Person& p, Id place);
  void arrest(Person& culprit, int32_t event);
  void watchDuty(Person& guard);
  void fireStep();
  void ignite(Id place, Id culprit);

  // custom.cpp
  void welcomeChild(Id child, Id mother);
  void comeOfAge(Person& p);
  std::string grownText(const Event& e, const std::string& who) const;
  std::string namingText(const Event& e, const std::string& who) const;
  std::string weddingWay(const Event& e) const;
  bool ringCracks(const Gathering& g);
  void headCount(const Gathering& g);
  float trialPull(const Person& p, const Gathering& g) const;  // how much they want to be in the room. justice.cpp

  // lore.cpp
  Teller teller(const Person& p) const;
  std::string oldStory(const Person& p, int n) const;
  const Past* grudgeStory(const Person& a, const Person& b) const;  // why their families do not speak, or null

  // power.cpp
  std::string powerTalk(const Person& p, bool trusted) const;
  bool secretive(const Person& p) const { return powers_ && p.faction >= 0 && powers_->list[static_cast<size_t>(p.faction)].kind == PowerKind::Outlaw; }

  // wild.cpp
  std::string beastText(int code, bool sure) const;     // "the wolves", "a bear", "Old Ragged"
  std::string wildTalk(const Person& p) const;
  std::string markName(int i) const { return past_ && i >= 0 && i < static_cast<int>(past_->marks.size()) ? past_->marks[static_cast<size_t>(i)].name : "the old places"; }
  std::string deepTalk(const Person& p) const;          // deep.cpp

  // magic.cpp
  float feelsMagic(const Person& p) const;
  Id mender(const Person& p) const;
  std::string magicTalk(const Person& p) const;

  // landmark.cpp
  std::string sightTalk(const Person& p) const;

  // faith.cpp
  void chooseGod(Person& p);
  void prayed(Person& p, float hours);
  std::string landmarkStory(const Person& p, int id) const;

  // craft.cpp
  std::string tasteTalk(const Person& p) const;

  // own.cpp
  void mastery(Person& p, float before);
  void part(Id who);
  void cherish(Person& p);
  void playerWeds(const Gathering& g);
  void expect(Person& p);
  void hearthDay();

  // people from elsewhere
  Id localOf(int32_t soul) const;                      // this settlement's record of a person, or None
  bool resident(const Person& p) const { return p.alive && p.inTown && !p.visitor && !p.player; }
  const std::string& placeCalled(PlaceKind k) const { return L(byKind_[static_cast<size_t>(k)][0]).name; }
  const std::string& siteName(int i) const { return i >= 0 && i < static_cast<int>(siteNames_.size()) ? siteNames_[static_cast<size_t>(i)] : name_; }

  int ageOn(const Person& p, int day) const { return bodyAge(p.folk, (p.alive ? day : p.deathDay) - p.birthDay); }  // how old their body is, in a human's years
  Household& houseOf(const Person& p) { return households_[static_cast<size_t>(p.household)]; }
  const Household& houseOf(const Person& p) const { return households_[static_cast<size_t>(p.household)]; }
  Person& P(Id i) { return people_[static_cast<size_t>(i)]; }
  const Person& P(Id i) const { return people_[static_cast<size_t>(i)]; }
  Place& L(Id i) { return places_[static_cast<size_t>(i)]; }
  const Place& L(Id i) const { return places_[static_cast<size_t>(i)]; }
  Business& B(Id i) { return businesses_[static_cast<size_t>(i)]; }
  const Business& B(Id i) const { return businesses_[static_cast<size_t>(i)]; }
  Vec2 spotIn(const Person& p, int8_t& floor) const;
  template <class A> void serialize(A& ar);

  const History* past_ = nullptr;         // belongs to the region; null in a town on its own
  const Powers* powers_ = nullptr;        // likewise
  const Wilds* wilds_ = nullptr;          // likewise
  const Depths* depths_ = nullptr;        // likewise
  const Magic* magic_ = nullptr;          // likewise
  const Life* life_ = nullptr;            // likewise
  const Sights* sights_ = nullptr;        // likewise
  const Strife* strife_ = nullptr;        // likewise
  const Justice* justice_ = nullptr;      // likewise
  const Customs* customs_ = nullptr;      // likewise
  const Guilds* guilds_ = nullptr;        // likewise
  const Animals* kept_ = nullptr;         // likewise
  const Campaign* war_ = nullptr;         // likewise
  const Nearness* near_ = nullptr;        // likewise
  const Vigil* vigil_ = nullptr;          // likewise
  const Omen* omen_ = nullptr;            // likewise
  const Craft* craft_ = nullptr;          // likewise
  bool founder_ = false, pot_ = true;     // led by the player who started it, and whether the chest feeds the hungry
  Id raising_ = None; float laid_ = 0;    // what its people are building together, and the hours put in since it was last looked at
  Hearth hearth_;                         // the player's home and work here
  Vec2 homeCell_;                         // where the settlement stands in the region
  std::vector<float> view_;               // the town's opinion of each power; it moves as people see and hear things
  std::string name_;
  uint64_t seed_ = 0;
  bool aging_ = true, inRegion_ = false;
  bool placed_ = false;                     // the game says where the player stands, not goTo()
  float pace_ = 75;                         // metres walked in a minute
  SiteKind kind_ = SiteKind::Town; Living living_ = Living::Market;
  int16_t index_ = 0; float scale_ = 1;  // size against a town of 330
  std::vector<std::string> siteNames_;    // every settlement in the region
  std::vector<Id> leaving_;               // households that have decided to go
  Rng rng_{1};
  Minute now_ = 0;
  TownMap map_;
  std::deque<Person> people_;
  std::deque<Place> places_;
  std::deque<Household> households_;
  std::deque<Business> businesses_;
  std::vector<Event> events_;
  int32_t nextEvent_ = 1;
  std::vector<Gathering> gatherings_;
  Weather weather_;
  float price_[kGoods] = {}, sold_[kGoods] = {}, demand_[kGoods] = {}, missed_[kGoods] = {};
  float treasury_ = 0, taxRate_ = 0.12f, harvest_ = 1.0f, crown_ = 0;
  Id mayor_ = None, player_ = None;
  int32_t feverUntil_ = 0;
  int fires_ = 0;
  int births_ = 0, deaths_ = 0, weddings_ = 0, arrivals_ = 0, departures_ = 0, thefts_ = 0;
  std::vector<std::vector<Id>> wakeRing_;  // one bucket per minute of the day

  // derived from the map; rebuilt on load
  std::vector<std::vector<uint8_t>> flow_;  // per place: direction to walk from every tile
  std::vector<uint16_t> travel_;            // how far apart doors are, in minutes at an ordinary 75 metres a minute
  std::vector<uint16_t> slow_;              // the same at pace_, when that is anything else
  int reach(Id a, Id b) const;              // travel_: what counts as near or far, whatever the walking speed
  int extra(Id a, Id b) const { return travelMinutes(a, b) - reach(a, b); }  // to leave this much earlier than usual
  std::vector<std::vector<Id>> byKind_;     // places of each kind
  std::vector<int32_t> eventAt_; int32_t eventBase_ = 0;  // event id to position
  std::vector<int32_t> foreign_;            // ids of events that came from elsewhere
  std::unordered_map<int32_t, Id> souls_;   // people born elsewhere; looked up, never iterated
  void indexEvents();
};

// Static facts
struct GoodInfo { const char* name; float base; float ration; };
const GoodInfo& goodInfo(Good g);
const char* placeKindName(PlaceKind k);
const char* roomKindName(RoomKind k);
const char* seasonName(Season s);
const char* weekdayName(int d);
const char* hobbyName(Hobby h);
std::string clockText(int minute);

}  // namespace hz
