// A stretch of country: land, roads, and the settlements along them. Each Town
// still runs on its own; the Region moves carts, travellers and news between
// them. Nothing jumps from one town to another without somebody carrying it.
#pragma once
#include "horizon/town.h"
#include "horizon/colony.h"
#include <memory>

namespace hz {

enum class Land : uint8_t { Sea, River, Plain, Meadow, Forest, Hill, Mountain };
constexpr float kCellKm = 0.3f;

struct RegionMap {
  int n = 0;                          // cells along each side
  std::vector<Land> land; std::vector<uint8_t> height, flow;  // flow: how much river runs through a cell
  Land at(int x, int y) const { return x < 0 || y < 0 || x >= n || y >= n ? Land::Sea : land[static_cast<size_t>(y * n + x)]; }
};

struct Site { std::string name; SiteKind kind = SiteKind::Village; Living living = Living::Market; int x = 0, y = 0; };
struct Road { int16_t a = 0, b = 0; std::vector<int32_t> cells; float km = 0, effort = 0; int32_t closedUntil = 0; };

struct Order { Plot plot = Plot::None; int town = 0, foe = -1; };
struct Lot { int16_t town = 0; Id business = None; Good good = Good::Grain; float qty = 0; };  // goods on a cart still belong to whoever made them

enum class Stage : uint8_t { Out, There, Back, Done };
struct Journey {
  int32_t id = 0; Errand errand = Errand::None; Stage stage = Stage::Out;
  int16_t from = 0, to = 0; std::vector<int16_t> via;   // settlements passed, first to last
  std::vector<Id> party, there;                         // the same people, by their numbers at home and at the far end
  int32_t host = 0;                                     // soul of whoever they are visiting
  Minute departT = 0, arriveT = 0, leaveT = 0;
  std::vector<Lot> cargo;
  int16_t robbed = -1;                                  // the power that stopped the cart
  int32_t met = -1; Id hurt = None;                     // the beasts they ran into, and which of them was hurt
};

struct Tie { int32_t a = 0, b = 0; };                   // family or close friends who live apart

// What one person would tell someone from another settlement.
struct Tale {
  int16_t town = 0, power = -1; int32_t id = 0; Ev kind = Ev::Birth; Minute t = 0; float amount = 0; std::string text;
  int32_t soulA = -1, soulB = -1, blamed = -1; int32_t day = 0; float strength = 0, feeling = 0; uint8_t retellings = 0; bool firsthand = false;
};

struct RegionConfig { uint64_t seed = 1; bool aging = true; int towns = 3, villages = 6; int startYear = lore::kYear; float walkMetresPerMinute = 75; };
struct RegionNews { Minute t; int town; int32_t event; };

class Region {
  friend struct Intrigue; friend struct Wildlife; friend struct Delving; friend struct Weave; friend struct Casting; friend struct Surveyor; friend struct Herald; friend struct Court; friend struct Revel; friend struct Broker; friend struct Keeper; friend struct Marshal; friend struct Confidant; friend struct Lamplighter; friend struct Houndsman;
 public:
  explicit Region(const RegionConfig& cfg);
  Region() = default;

  void advance(int minutes);
  void setWalkMetresPerMinute(float metres) { for (auto& t : towns_) t->setWalkMetresPerMinute(metres); }  // inside towns; journeys between them keep their times
  void sync();                                          // let the rest of the region catch up with the player
  Minute now() const { return now_; }
  int size() const { return static_cast<int>(towns_.size()); }
  const Town& town(int i) const { return *towns_[static_cast<size_t>(i)]; }
  Town& at(int i) { return *towns_[static_cast<size_t>(i)]; }  // for talking and deeds; call sync() afterwards
  const std::string& name() const { return name_; }
  const RegionMap& map() const { return map_; }
  const std::vector<Site>& sites() const { return sites_; }
  const std::vector<Road>& roads() const { return roads_; }
  const std::vector<Journey>& journeys() const { return journeys_; }
  std::vector<int16_t> route(int a, int b, bool shut = false) const;  // settlements on the best open road, or empty. shut: count the closed ones too
  int minutesBetween(int a, int b) const;               // on foot; -1 when there is no way through
  Vec2 where(const Journey& j, double t) const;         // in cells
  float traded(int from, int to, Good g) const { return flow_[static_cast<size_t>((from * size() + to) * kGoods + static_cast<int>(g))]; }  // units a week, lately
  std::vector<RegionNews> news(int max) const;
  const History& history() const { return *history_; }
  const Powers& powers() const { return *powers_; }
  const Wilds& wilds() const { return *wilds_; }
  const Depths& depths() const { return *depths_; }
  const Magic& magic() const { return *magic_; }
  const Life& life() const { return *life_; }
  const std::vector<Landmark>& landmarks() const { return sights_->list; }  // fixed when the region is made, apart from `seen`
  Vec2 where(const Venture& v, double t) const;
  Vec2 where(const Band& b, double t) const;            // in cells
  Vec2 where(const Hunt& h, double t) const;
  Vec2 where(const Host& h, double t) const;
  std::string beastPlace(int32_t band, int from) const; // "6 km north-east of Aldermoor"
  uint64_t hash() const;

  // --- the player
  void addPlayer(int town, const std::string& given, const std::string& family);
  int playerTown() const { return player_; }
  DeedResult travel(int town);
  // For a game that moves the player itself. No time passes in either call.
  DeedResult placePlayer(int town);                     // at its gate, wherever they were; says what the town made of it, if anything
  bool placeOutside(Vec2 cell);                         // in open country, in map cells; call it again as they move
  bool playerOutside() const { return outside_; }       // then playerTown() is the town they last left
  Vec2 playerCell() const;                              // where they are on the map, in town or out
  void renamePlayer(const std::string& given, const std::string& family);
  // Who they were before this. Brings the player into the world, or settles the past of one who has done nothing yet. origin.cpp
  std::string beginRefusal(const Start& s) const;       // why it can't be, or empty
  DeedResult begin(const Start& s);                     // the text is their first morning
  void setPlayerFolk(Folk f);                  // which people the player belongs to

  // Joining a power, working for it, rising in it, leading it, or selling it out. power.cpp
  DeedResult askToJoin(Id member);
  DeedResult leavePower();
  DeedResult askTask(Id member);
  std::string taskText() const;
  DeedResult challenge();                               // for the lead
  DeedResult order(const Order& o);                     // leaders only
  float cost(const Order& o) const;
  std::string chance(const Order& o) const;             // why not, or empty when it can be done
  DeedResult betray(int32_t scheme);                    // warn whoever it is aimed at

  // Hunting, and being hunted. wild.cpp
  DeedResult hunt(int32_t band, Way how, int helpers);  // helpers are people of this town, and want paying
  float odds(int32_t band, Way how, int helpers) const;
  int huntMinutes(int32_t band, Way how) const;
  std::string facingText() const;                       // what is standing in the way, or empty; out in the country, look after every advance()
  DeedResult face(Stance s);
  // The same meetings for a game that shows them, where they are fought and not told about. Only out in the country
  bool rouse(int32_t band);                             // the player has gone for them, or walked in among them
  int inHand() const;                                   // the Form of what they would fight with, or -1 for a walking stick
  float force() const;                                  // of one blow. A stick in a stranger's hand is 1
  float mauled(float hit, std::string& text);           // a blow lands, unless an animal of theirs gets in between. How badly hurt they are now
  float packStrength() const { return beside(false); }  // what the animals with them add
  DeedResult throwFood();                               // ok: whatever it is would rather have that
  DeedResult faced(int32_t band, int felled, bool down);  // it is over. Down: the player could not go on, and hours have gone by

  // Going into the old places. deep.cpp
  int delveMinutes(int mark) const;                     // on foot from the player's town
  DeedResult enter(int mark, int helpers, int torches);
  DeedResult step(int hall, bool careful);
  DeedResult search();
  DeedResult force(int gap);                            // clear rubble, or open a lock with or without its key
  DeedResult take(int relic);                           // relics are numbered by relicId()
  DeedResult readRelic(int relic);
  DeedResult stand(Stance s);                           // when something has noticed the player
  float deepOdds(Stance s) const;
  std::vector<int32_t> namesKnown() const;              // read somewhere in this place
  DeedResult speakName(int32_t figure);
  DeedResult freeTrapped();
  DeedResult leaveDeep();
  DeedResult sellRelic(int relic);
  DeedResult giveRelic(int relic, Id to);
  const Relic* relic(int id) const;
  std::string relicName(int id) const;
  std::string relicText(int id) const;
  std::string delveText(int mark) const;                // from outside
  std::string hallText() const;
  std::string deepFacing() const;
  // The same for a game that shows it: what has noticed them is fought where it stands
  enum class Bout : uint8_t { Won, Fed, Down };
  float deepMauled(float hit, std::string& text);       // somebody with them may take it instead. How badly hurt they are now
  float deepStruck(Id who, float hit, std::string& text);  // the same, for somebody with them. Below zero when it has killed them
  // People who come along on foot, out of town and down into the old places. They live their day until the player leaves, and go home when the player comes back.
  DeedResult askAlong(Id who);
  float mettle(int t, Id who) const;                    // how much use somebody is in a fight, from about 0.3 to 2.5
  DeedResult sendBack(Id who);                            // in town they are told not to wait. Outside they walk home
  float companyFee(Id who) const;                       // coins, given to them at the gate. Friends want nothing
  const std::vector<Id>& company() const;
  bool companyOut() const;                              // they are with the player now
  int companyTown() const;
  DeedResult deepSlip(int hall);                        // out through an open way while it is still coming. It stays where it lives
  DeedResult deepThrow();                               // ok: it would rather have that. Then it is Fed
  DeedResult deepFaced(Bout how);

  // People who mean the player harm, for the same kind of game: somebody they have squared up to, whoever a power has sent
  // after them, or robbers near where outlaws hide. Nobody is killed. Without fightByHand() the last two go on as they always did. power.cpp
  enum class Quarrel : uint8_t { None, Brawl, Sent, Robbers };
  struct Foes { Quarrel why = Quarrel::None; Id who = None; int16_t power = -1, count = 0; Minute until = 0; float asks = 0; };  // who: only in a brawl
  void fightByHand(bool on) { byHand_ = on; foes_ = Foes(); }
  bool byHand() const { return byHand_; }
  void quarrel(const Foes& f) { foes_ = f; }            // for a game, or a story, with reasons of its own
  const Foes& foes() const { return foes_; }            // Sent ones are somewhere about in the player's town, and wait their chance
  std::string foesText() const;
  DeedResult squareUp(Id who);                          // ok: they have put their fists up
  float foesStruck(float hit, std::string& text);       // a blow lands. How badly hurt they are now
  DeedResult payFoes();                                 // ok: they have taken it, and it is over
  DeedResult foesOver(int felled, Bout how);            // Fed: nobody won, because the player got away

  // Learning what cannot be learned, using it, and answering for it. magic.cpp
  DeedResult learnFrom(Id teacher);
  int hermitMinutes(int exile) const;                   // on foot from the player's town; -1 when nobody lives there
  DeedResult visitHermit(int exile, bool learn);        // there and back
  std::string castRefusal(School g) const;                // why not, or empty
  DeedResult study(School g);                         // an evening with a book; slower than a teacher, and it only goes so far
  DeedResult enchant(int32_t thing, School bound);    // put a school you know into something you made
  std::string castCheck(School g, int target, size_t& which) const;
  float charmed(School g) const;                      // how much of it is in what you carry, 0..1
  std::string inventRefusal(School a, School b) const;
  DeedResult invent(School a, School b, const std::string& name);
  DeedResult castSpell(int spell, int target);
  DeedResult cast(School g, int target);                  // a person for mending, sight and cursing; a haunting's id for the dead; otherwise nothing
  DeedResult askBlessing();                             // or, for the banished, a way back in
  std::string chargeText() const;                       // what the player stands accused of, or empty
  DeedResult answerCharge(Plea plea);

  // A life of their own, and whoever carries it on. own.cpp
  int homeTown() const;                                 // where the player lives, or -1
  int loveTown() const;                                 // where whoever they love lives, or -1
  DeedResult takeHome(Id place, bool buy);
  DeedResult suit(Suit what, Id who);
  void setPlayerBody(bool female);
  std::vector<Heir> heirs() const;                      // best first
  DeedResult nameHeir(int32_t soul);
  DeedResult setReturns(bool on);                       // whether dying passes the life on (false) or the player gets up again. Any time, even at the last
  DeedResult handOver(int32_t soul);                    // while still living, once they are old enough

  // What stands on the skyline. landmark.cpp
  std::vector<int32_t> inSight(Vec2 cell) const;        // landmarks near enough to be seen on a clear day, nearest first; hills in the way are up to whoever draws them
  std::string landmarkText(int id) const;               // what it looks like, and more once the player has been
  std::string landmarkPast(int id) const;               // who made it, when, and why
  int landmarkMinutes(int id) const;                    // on foot from the player's town
  DeedResult visitLandmark(int id, Id with = None);     // there and back, alone or with somebody from this town

  // Working with their hands. Any combination can be tried: the result comes from what the materials are like. craft.cpp
  const Craft& craft() const { return *craft_; }
  std::vector<Growing> growing(Ground g) const;         // what can be found within a short walk, at this time of year; empty when there is no such ground
  DeedResult gather(Ground g, Stuff want = Stuff::Count);  // two and a half hours, looking out for one thing in particular or for anything
  static Stuff gleaning(LandmarkKind k);                // what is found there and nowhere else, or Count
  DeedResult glean(int landmark);                       // once a season; visitLandmark does it by itself
  std::string shopRefusal() const;                      // why nothing can be bought or sold where the player stands, or empty
  std::vector<Offer> offers() const;                    // unworked materials for sale here
  DeedResult buyStuff(Stuff s, int n);
  float offerFor(int32_t thing) const;                  // what they would pay for one here; 0 when they don't want it
  DeedResult sellThing(int32_t thing);
  std::string whyNotMake(Verb v, const std::vector<int32_t>& things) const;  // the wrong place, or empty
  float toll(Verb v) const;                             // for the use of somebody else's fire
  DeedResult make(Verb v, const std::vector<int32_t>& things, Form shape = Form::Raw, Heat heat = Heat::Steady);  // one of each; 0 is water
  DeedResult nameThing(int32_t thing, const std::string& name);
  DeedResult useThing(int32_t thing);                   // eat it, drink it, rub it in, light it, play it, put it on or take it in hand
  DeedResult giveThing(int32_t thing, Id who);
  DeedResult dropThing(int32_t thing);

  // Raising a house on an empty plot: buy it, plan it, bring what it is made of, and put in the hours. house.cpp
  const Homestead& homestead() const { return *homestead_; }  // after `changes` goes up, some Place has new rooms and must be drawn again
  int houseAt(int town, Id place) const;                // a number in homestead().houses, or -1
  float plotPrice(Id place) const;
  std::string whyNoPlot(Id place) const;
  DeedResult buyPlot(Id place);
  int roomsAcross(Id place) const;                      // how many rooms fit side by side behind the main one
  static std::vector<Stuff> buildingStuff(Need n);      // everything that would do
  static float houseBurns(const Plan& p);               // 1 is like any other house
  std::string whyNotPlan(Id place, const Plan& p) const;
  DeedResult planHouse(Id place, const Plan& p);        // until the first wall goes up
  float houseNeeds(int house, Need n) const;            // measures, altogether
  float houseHours(int house) const;
  Need houseStage(int house) const;                     // what is being worked on; Count when it is finished
  DeedResult bringStuff(Id place, Need n);              // out of what the player carries
  float haulPrice(int house, Need n) const;             // to have the rest carted in; 0 when it can't be, or isn't needed
  DeedResult haulStuff(Id place, Need n);
  std::string whyNotBuild(Id place) const;
  DeedResult buildShift(Id place);                      // four hours
  DeedResult hireHands(Id place, int n);                // every working day until it is done
  DeedResult changeRoom(Id place, bool upstairs, int room, Chamber to);
  DeedResult showThing(Id place, int32_t thing);        // put something finished on a shelf
  DeedResult takeDown(Id place, int n);

  // Starting a settlement in the wild. It becomes one more town(), with a site and a road; after `changes` goes up, look again. colony.cpp
  const Realm& realm() const { return *realm_; }
  const Strife& strife() const { return *strife_; }
  // Customs: festivals, other people's great days, songs, stories, dice, and friends as good as family. custom.cpp
  const Customs& customs() const { return *customs_; }
  const Gathering* festivalNow(int town) const;         // or null
  int festivalDays(Season* which = nullptr) const;      // days until the next one
  std::vector<Invite> invitations() const;              // in the player's town, soonest first
  DeedResult attend(int index);                         // go, and wait for it to begin if it is soon; an index from invitations()
  std::string contestRefusal(Contest k) const;          // why not, or empty
  DeedResult compete(Contest k);                        // at a festival: waits for it, and takes part
  std::string showRefusal(Contest k) const;
  DeedResult perform(Contest k);                        // an hour of Story or Music in the tavern, once an evening
  DeedResult dice(int stake, bool cheat);               // in the tavern, or at a festival
  DeedResult swearKin(Id who);                          // as binding as blood

  // The Five Hands, and the contracts they live on. Contracts are numbered by Job::id. guild.cpp
  const Guilds& guilds() const { return *guilds_; }
  std::vector<Id> handPeople(Hand h) const;             // members in the player's town; nobody, until a hidden Hand has been found
  std::vector<int32_t> jobsHere() const;                // the player's own first, then what is on offer in this town
  std::string jobTitle(int32_t id) const;               // "Guard the Salt and Sparrow"
  std::string jobText(int32_t id) const;
  float jobPay(int32_t id) const;                       // what the player would be handed, after the Hand has had its share
  std::vector<std::string> jobWays(int32_t id) const;   // the ways it can be done, in the order workJob() counts them
  std::string jobRefusal(int32_t id, int way) const;    // why not now, or empty
  std::string joinRefusal(Hand h) const;
  DeedResult seekHand(Hand h);                          // an evening in the tavern, asking after the ones that hide
  DeedResult joinHand(Id member);
  DeedResult leaveHand(Hand h);
  DeedResult takeJob(int32_t id);
  DeedResult dropJob(int32_t id);
  DeedResult workJob(int32_t id, int way);
  DeedResult warnOf(int32_t id);                        // tell whoever it is aimed at
  DeedResult turnIn(Id member);                         // give one of the hidden Hands to the watch

  // Animals that belong to somebody, and how to win over the ones that don't. Numbered by Animal::id. kept.cpp
  const Animals& kept() const { return *kept_; }
  // Being close to people. near.cpp
  const Nearness& nearness() const { return *near_; }
  std::vector<int32_t> outingsOpen() const;             // what the player has been asked to or has agreed to, the soonest first
  std::string outingText(int32_t id) const;
  DeedResult answerOuting(int32_t id, bool yes);        // a no can also take back a yes
  std::string outingRefusal(int32_t id) const;          // why the player can't go now, or empty
  DeedResult keepOuting(int32_t id);                    // waits until the hour, if it is today
  std::string alongRefusal(Id who, OutingKind k) const;
  DeedResult askAlong(Id who, OutingKind k);            // Supper at the player's home, Drink, Hobby or Walk
  DeedResult confide(Id who);                           // ask what is on their mind
  std::string betrayRefusal(int index, Id to) const;
  DeedResult betray(int index, Id to);                  // repeat something told in confidence; index into nearness().told
  std::string hopeText(Id who) const;                   // what they want, and what is in the way
  std::vector<HopeWay> hopeWays(Id who) const;
  DeedResult helpHope(Id who, int way, Id other);
  // The night the Lantern Spire went out. People are known by soul where they may live in another settlement. quest.cpp
  const Vigil& vigil() const { return *vigil_; }
  int spireMark() const;                                // its landmark id, or -1
  std::string spireHint() const;                        // where things stand, without hurrying anybody
  std::string spireBlame(int town) const;               // whom they blame there, once the player has asked
  std::vector<Id> spireLost() const;                    // people in the player's town who are missing something
  DeedResult askSpire(Id who);
  bool atSpire() const;                                 // out in the country, and standing at the foot of it or up in it
  std::string spireRefusal() const;                     // why the player can't climb it now, or empty
  DeedResult climbSpire();                              // there and back
  std::vector<int32_t> spireDear() const;               // whom the player loves enough to give up, the dearest first
  DeedResult giveOwn(int32_t soul);                     // the player's side of it is gone for good
  std::string offerText() const;                        // what a friend says when they offer theirs, or empty
  DeedResult takeOffer();
  DeedResult refuseOffer();
  std::string smallRefusal(Id who) const;
  DeedResult askSmall(Id who);                          // the long way: twelve people, from three settlements
  int smallTowns() const;
  DeedResult lightTogether();
  DeedResult leaveDark();
  std::string strangerText(Id who) const;               // empty unless the player gave them up
  DeedResult meetAgain(Id who);                         // once a day
  std::string spireLook(bool seen) const;               // empty while it has never gone out
  void spireShown() { vigil_->shown = true; }           // the player has been told about the night
  // Black dogs: somebody is in danger soon. omen.cpp
  const Omen& omen() const { return *omen_; }
  std::string dogText() const;                          // what the player knows about it, or empty
  std::string dogRefusal() const;                       // why nothing can be done from here, or empty
  DeedResult followDog();                               // at night: where the danger is
  DeedResult warnDog();                                 // tell whoever it follows. They may not listen
  DeedResult stayBy();                                  // be there when it comes
  void dogShown() { omen_->shown = true; }              // the player has been told that it was seen
  std::vector<int32_t> myAnimals() const;
  std::vector<int32_t> animalsHere() const;             // other people's, and ones left behind, where the player stands
  std::vector<int32_t> waitingHere() const;             // all over this town: whoever they belong to is not coming back
  Id animalPlace(int32_t id) const;                     // where in its town to draw it, or None when it is out with the player
  std::string animalText(int32_t id) const;
  std::vector<AnimalSale> animalsForSale() const;             // in this town, this week
  DeedResult buyAnimal(Kin k);
  std::string careRefusal(int32_t id, Care what) const; // why not now, or empty
  DeedResult careFor(int32_t id, Care what);            // each once a day; sitting with other people's is allowed, and feeding one that waits
  std::string alongRefusal(int32_t id) const;
  DeedResult takeAlong(int32_t id, bool on);            // two at most
  std::string rideRefusal(int32_t id) const;
  DeedResult ride(int32_t id);                          // -1 to get down
  const Animal* mount() const;                          // what the player is riding, or null
  float ridePace() const;                               // how many times faster than on foot; 1 when walking
  int travelMinutes(int to) const;                      // to another town as they are now, riding or walking; -1 when there is no way through
  bool nameAnimal(int32_t id, const std::string& name);
  DeedResult letGo(int32_t id);
  std::string speakRefusal() const;
  DeedResult speakWith(int32_t id);                     // what it has to say, for those with the gift
  float wooed(int32_t band) const;                      // how far the player has won over some wild animals; 100 is enough
  std::string approachRefusal(int32_t band, Manner how) const;
  float approachOdds(int32_t band, Manner how) const;
  DeedResult approach(int32_t band, Manner how);        // there and back, like hunt()
  std::string eggRefusal(int32_t band) const;
  float eggOdds(int32_t band) const;
  DeedResult takeEgg(int32_t band);                     // from a gryphon's nest, in spring

  // The war, when it comes to the Vale. campaign.cpp
  const Campaign& campaign() const { return *war_; }
  std::string warText(int town) const;                  // how things stand in one settlement, or empty
  std::string hostText(int side) const;                 // one army: where, how many, and in what temper
  float battleOdds(int town) const;                     // that whoever came to fight there will win, as anybody can judge it from the wall
  std::vector<WarDeed> warDeeds() const;                // what there is to do about it where the player stands
  std::string warRefusal(WarDeed k) const;              // why not now, or empty
  DeedResult warDeed(WarDeed k);
  // The same battle for a game that shows it, where the player stands in it instead of being told about it
  bool byArmy() const;                                  // out in the fields, where an army has its camp or is about to fight
  std::string joinRefusal(WarDeed k) const;             // Line, Bow or Stretcher, in the open
  DeedResult joinBattle(WarDeed k);                     // say where they will be. No time passes
  float struck(float hit);                              // a blow lands on them. How badly hurt they are now
  DeedResult leaveBattle(bool stood, int felled, int carried);  // it is over, or they are out of it. Stood: whether they were there

  // Crimes, clues and trials. Cases are numbered by Case::id. justice.cpp
  const Justice& justice() const { return *justice_; }
  std::string caseText(int32_t id) const;               // what is known about it in the town
  std::string clueText(const Case& c, const Clue& k) const;  // "A red hair, caught on the latch"
  float proof(int32_t id, Id who) const;                // what the player could show against somebody: 0 nothing, 1 as good as certain
  DeedResult examine(int32_t id);                       // go and look at the place; forty minutes
  bool fresh(const Case& c) const;                      // whether what was left behind still lies there
  DeedResult pickOut(int32_t id, int clue);             // by whoever saw it lying there with their own eyes; three minutes
  DeedResult question(int32_t id, Id who);              // what they saw, or where they were
  DeedResult accuse(int32_t id, Id who);                // at the watch house; also reopens a case that went wrong
  DeedResult testify(int32_t id, bool against);         // about somebody else's charge, before the trial
  int32_t summons() const;                              // the case the player must answer, or -1
  DeedResult standTrial(Answer how, Id blame = None);   // on the day, in the High Hall, between ten and six

  float crownLean(int town) const;                      // -100 all for Valcourt .. 100 all for Ysmere
  DeedResult speakFor(Cause what);                      // in the square of the player's town, once a day
  DeedResult fund(Cause house, int coin);
  int colonyOf(int town) const;                         // a number in realm().list, or -1
  std::vector<Living> livingsAt(Vec2 cell) const;       // what people could live by there, best first
  std::string groundText(Vec2 cell) const;
  int foundMinutes(Vec2 cell) const;                    // to walk there
  std::string whyNotFound(Vec2 cell) const;
  DeedResult found(Vec2 cell, const std::string& name, Living living);  // walks there first, unless they are out in the country already
  DeedResult invite(int colony, Id who);                // somebody in the town where the player is, and everyone they live with
  DeedResult callSettlers(int colony);                  // tell a whole town about it
  DeedResult bringFamily(int colony);                   // walk there with everyone in the player's household
  std::vector<Id> couldRaise(int colony) const;         // a plot for each kind of building there is room for
  float raiseHours(const Colony& w, Id place) const;
  float raiseCost(const Colony& w, Id place) const;     // from the chest; what can't be paid for takes longer instead
  DeedResult raiseNext(Id place);
  DeedResult lendHand();                                // four hours on whatever is going up
  DeedResult setLaw(int colony, int tax, bool open, bool pot);
  DeedResult chest(int amount);                         // into the common chest, or out of it when negative
  float regardIn(const Colony& w) const;                // -100..100
  int underCanvas(int town) const;                      // households without a roof there, or on their way
  int journeysTo(int town) const;

  // --- outside forces
  void closeRoad(int road, int days);

  std::vector<uint8_t> save() const;
  bool load(const std::vector<uint8_t>& bytes);

 private:
  std::string companion(int town, int32_t daysOld);     // a dog that has been theirs for years; its name. kept.cpp
  void shapeLand(Rng& rng);
  void settle(Rng& rng, int towns, int villages);
  void layRoads();
  void bindFamilies();
  // lore.cpp
  void tracePeople();
  void commemorate();
  void keepChronicle();
  // wild.cpp
  void fillWilds();
  void wilderness();
  void toldOfBeasts(Journey& j, int t, const std::vector<Id>& here);
  bool waylaid(int to);
  DeedResult walkTo(int to);
  void leaveTown();
  void enterTown(int to);
  void noticed(Minute until);                           // by whatever is near, while they are out in the country
  DeedResult faceOutside(Stance s);
  std::string homeFromTheWild();                        // the first town to see them hears about it, and pays what it owes
  bool wildsSound() const;
  std::vector<Id> companions(int t, int want, bool bold);
  void musterCompany();                                      // whoever said they would come steps out of the gate with the player
  std::string disband();                                // and back in again
  void depart(int t, Id who, Why why);
  void homecome(int t, Id who);
  void harm(int t, Id who, float by);
  float mightOf(int32_t band) const;
  int32_t cullBand(int32_t band);                       // kills it, and says what it was
  float celebrate(int32_t slain, const std::vector<Id>& party);  // returns the bounty paid
  // deep.cpp
  void openDepths();
  void underground();
  int delveWalk(int town, int mark) const;
  std::string goHome();
  bool depthsSound() const;
  // magic.cpp
  void wakeMagic();
  void enchantment();
  DeedResult lesson(int32_t soul, const std::string& given, const std::string& scene);
  std::string secretOf(Id who) const;
  bool magicSound() const;
  // own.cpp
  void mortality();
  void comeBack();
  std::string passOn(int32_t soul, bool dies);
  bool lifeSound() const;
  // landmark.cpp
  void raiseLandmarks(uint64_t seed);
  bool sightsSound() const;
  // craft.cpp
  float armed() const;                                  // how much better a fight goes for what is in their hand
  float turned(float hit) const;                        // what is left of a blow after what they are wearing
  bool craftSound() const;
  static bool thingSound(const Thing& t);
  // house.cpp
  void homesteads();
  void laid(int house, float hours, float skill);
  void finishHouse(int house);
  void layRooms(const Dwelling& h);
  float houseGrade(const Dwelling& h, int32_t today) const;
  bool housesSound() const;
  // colony.cpp
  int trackTo(int x, int y, int from, Road& out) const; // the easiest way from a cell to a settlement not yet joined to `from`; region.cpp
  int settleAt(int x, int y, const std::string& name, Living living);
  float wander(int from, Id household, std::string* why) const;
  DeedResult movedIn(int from, int to, const std::vector<Id>& all, const DeedResult& walked);
  bool drift(Colony& w);
  void diaryOf(Colony& w, const std::string& line);
  void chooseNext(Colony& w);
  void raiseOn(Colony& w);
  void provide(Colony& w);
  void settlements();
  void stirStrife(uint64_t seed);
  void strifeDaily();
  void openCourts(uint64_t seed);
  void courts(int hour);
  void verdicts();                                      // at twenty to eleven, with the room full
  Minute nextStop(Minute end) const;                    // the next time something happens to the whole region
  bool justiceSound() const;
  void openCustoms(uint64_t seed);
  void revels(int hour);
  bool customsSound() const;
  void openHands(uint64_t seed);
  void handsHourly(int hour);
  bool handsSound() const;
  void openKept(uint64_t seed);
  void openOmen(uint64_t seed);
  void omenHourly(int hour);
  void callOff(int32_t job);                            // guild.cpp: it will not be done now
  bool omenSound() const;
  void openVigil(uint64_t seed);
  void vigilHourly(int hour);
  bool climbTo(const std::vector<Id>& with);
  void climbDown(const std::vector<Id>& with);
  bool vigilSound() const;
  void openNear(uint64_t seed);
  void neighbourly(int hour);
  bool nearSound() const;
  void tending(int hour);
  void sweepWilds();                                    // wild.cpp
  int trek(int minutes) const;                          // a walk, done at the pace of whatever they are riding
  float beside(bool underground) const;                 // what the animals with them are worth in a fight
  float noses(Kin k) const;                             // how much use one of that kind is being, 0..1
  float shielded(float hit, std::string& text);         // an animal may take it instead
  bool keptSound() const;
  void raiseWar(uint64_t seed);
  void campaigning(int hour);
  bool warSound() const;
  int far_(int a, int b) const;                         // for a walker, whether the roads are open or not
  void soldiersFall(int lost);                          // strife.cpp
  void chronicle(const std::string& s);
  void makePeace(int heir);
  void riseNear(int town);                              // wild.cpp
  bool castOut(int town, Id who, int days);            // magic.cpp: to live somewhere else until they are forgotten
  bool strifeSound() const;
  bool realmSound() const;
  // power.cpp
  void raisePowers();
  void intrigue();
  void finishTask();
  void setPlayerFaction();
  void watchPlayer();                                   // whose side the player's doings help or hurt
  bool powersSound() const;
  bool historySound() const;                            // every number in a loaded history points at something
  void hourly();
  // people
  int homeOf(int32_t soul) const;
  Id mirror(int src, Id who, int dst, int depth);
  Id meetPlayer(int t);
  bool canGo(int t, const Person& p) const;
  bool send(Errand why, int from, int to, const std::vector<Id>& party, int32_t host, std::vector<Lot> cargo);
  bool setPath(Journey& j, int from, int to);
  void robbedOnRoad(int power, int town, Id carter);     // the news arrives with the carter
  void arrive(Journey& j);
  void turnBack(Journey& j);
  void comeHome(Journey& j);
  void migrate(int src, Id household, int dst);
  void visits();
  void marketDay();
  void movers();
  int bestMove(int from, Id household);
  // news
  bool tell(int src, const Memory& m, Tale& out, bool everything) const;
  int32_t record(int dst, const Tale& t);
  void remember(int dst, Id who, const Tale& t);
  // trade
  void sendCarts();
  float loadCart(int from, int to, float room, std::vector<Lot>& lots) const;
  void take(std::vector<Lot>& lots);
  void sell(int at, int carter, std::vector<Lot>& lots);
  float spare(int t, Good g) const;
  float wanted(int t, Good g) const;
  template <class A> void serialize(A& ar);

  std::string name_;
  Rng rng_{1};
  Minute now_ = 0;
  RegionMap map_;
  std::vector<Site> sites_;
  std::vector<Road> roads_;
  std::vector<std::unique_ptr<Town>> towns_;
  std::vector<Journey> journeys_;
  int32_t nextJourney_ = 1;
  std::vector<Tie> ties_;
  struct Moved { int32_t soul; int16_t town; };
  std::vector<Moved> moved_;                            // sorted by soul
  std::vector<float> flow_;
  std::unique_ptr<History> history_;                    // on the heap, so the towns' pointers survive a move
  std::unique_ptr<Powers> powers_;
  std::unique_ptr<Wilds> wilds_;
  std::unique_ptr<Depths> depths_;
  std::unique_ptr<Magic> magic_;
  std::unique_ptr<Life> life_;
  std::unique_ptr<Sights> sights_;
  std::unique_ptr<Craft> craft_;
  std::unique_ptr<Homestead> homestead_;
  std::unique_ptr<Realm> realm_;
  std::unique_ptr<Strife> strife_;
  std::unique_ptr<Justice> justice_;
  std::unique_ptr<Customs> customs_;
  std::unique_ptr<Guilds> guilds_;
  std::unique_ptr<Animals> kept_;
  std::unique_ptr<Nearness> near_;
  std::unique_ptr<Vigil> vigil_;
  std::unique_ptr<Omen> omen_;
  std::unique_ptr<Campaign> war_;
  std::vector<int32_t> chronicled_;                     // the last event in each town that has been considered
  int player_ = -1;
  bool outside_ = false; Vec2 cell_{};                  // out in the country, when the game says so
  bool byHand_ = false; Foes foes_;                     // only while it lasts, so not saved
  void footpads(Minute t);                              // whether robbers step out now
  Minute wary_ = 0;                                     // nothing new bothers them before this
  std::vector<int32_t> trophies_; int32_t mauled_ = -1; // beasts met out there that no town has heard of yet
};

}  // namespace hz
