// Names and beliefs from the lore workbook. See world.h.
#include "horizon/world.h"

namespace hz::lore {

const char* const kWorld = "Primordia";
const char* const kEra = "the Concord";
const char* const kLand = "Bretonnia";
const char* const kRegion = "the Vale of Embers";
const char* const kCity = "Aldermoor";
const NamedTown kTown[kTowns] = {
  {"Millbrook", Living::Farming, "We grind the grain for the whole Vale, and we remember who was late to pay."},
  {"Thornwick", Living::Farming, "It's cider country, this. And there is no ghost, whatever they tell you in Millbrook."},
  {"Ravenholt", Living::Logging, "Charcoal, mostly. We don't talk a lot."}};
const char* const kQueen = "Queen Maronne";
const char* const kSpire = "the Lantern Spire";
const char* const kNoble[6] = {"Valcourt", "Ysmere", "Tarrant", "Ravensworth", "Orrendel", "Caradoc"};
const char* const kFoe[kFoes] = {"the Nordheim raiders", "the Union loyalists", "the Gray Hand", "the rebel dukes", "the Imperial collectors"};
const char* const kGuild[3] = {"the Lantern Exchange", "the Silver Scale", "the Weighmasters"};
const char* const kHand[3] = {"the Common Hands", "the Hammer and Loom", "the Tallow Lamp"};
const char* const kOrder[3] = {"the Lamplighters", "the White Vigil", "the Keepers of the Star"};
const char* const kCreed[3] = {
  "Worship's a habit of kindness, that's how the Lamplighters have it. All Nine, and no favourites.",
  "The White Vigil say every spell's a prayer, whether you mean it or not. So mind who's listening.",
  "The Keepers of the Star say none of them should be louder than the rest, above or below. So they watch."};
const char* const kGang[4] = {"the Low Road", "the Hollow Men", "the Grey Cloaks", "the Magpies"};

const Pair kPair[kPairs] = {
  {"Solenne", "the Lamp", true, "dawn, truth and hope", "Vask", "the Veil", "a lie that will hold"},
  {"Orrun", "the Hearth", false, "home, bread and family", "Ghessa", "the Open Door", "the road out"},
  {"Thalvor", "the Shield", false, "courage and protection", "Karroth", "the Hammer", "the strength to take it back"},
  {"Wennet", "the Green", true, "harvest, birth and healing", "Murrow", "the Rot", "somebody else's field to fail"},
  {"Corvane", "the Scale", false, "law and oaths", "Lethis", "the Bargain", "a better price than I deserve"},
  {"Maren", "the Tide", true, "travel, luck and the sea", "Othrec", "the Deep", "the sea to keep what it took"},
  {"Ithrane", "the Page", true, "learning and careful magic", "Sephrax", "the Whisper", "to be told what I'm not meant to know"},
  {"Dorrim", "the Anvil", false, "craft and honest work", "Skarn", "the Spark", "one idea that changes everything"},
  {"Nehela", "the Quiet", true, "a gentle death and memory", "Morvane", "the Unburied", "one more day with somebody"}};
const char* godName(int g) { return g < 0 || g >= kGods ? "nobody" : isDevil(g) ? kPair[g - kPairs].devil : kPair[g].deity; }
std::string godFull(int g) { return g < 0 || g >= kGods ? "nobody" : std::string(godName(g)) + ", " + (isDevil(g) ? kPair[g - kPairs].mask : kPair[g].title); }

const Tale kTale[kTales] = {
  {"Dame Isaude", "Dame Isaude of Aldermoor held the bridge alone for a whole night, and in the morning there was still a bridge. She was the cook. People forget that part, and they shouldn't",
    "Dame Isaude fought a hundred knights on a bridge with a SOUP LADLE"},
  {"Björn the Winter King", "Björn the Dragonborn broke the Elven Union, and was the first king that humans ever had. The Winter King, they called him. He was a Nordheimer, and they'll tell you so",
    "the Winter King isn't dead. He's asleep under a mountain, and if you're bad he turns over"},
  {"Empress Livia Aurelian", "Livia Aurelian talked seven armies into going home. That was the start of the Concord, and the start of paying for it",
    "the first Empress told seven armies to go to bed, and they DID"},
  {"Queen Caelwyn", "Queen Caelwyn was the last to rule the Elven Union. Half my family would call her a martyr and the other half a tyrant, so we don't bring her up at table",
    "Queen Caelwyn was the last queen of all the elves, and she wrote letters nobody is allowed to read"},
  {"the Breaking", "the great moon was whole once. The Deities made the world, the Devils spoiled it, and the moon cracked when they were thrown down",
    "somebody dropped the moon"},
  {"the builders", "the pale stones with no joints in them were put up by people before there were elves, or humans. Both, my grandmother used to say, before there was a both",
    "giants built the white stones. That's why the doors are too big"},
  {"the college", "the greatest school of magic there ever was blew itself up one morning, and left a hole you can't see across. Every land signed the Concord that year. They were frightened, that's all it was",
    "there was a school for wizards and now there's a HOLE"}};

}  // namespace hz::lore
