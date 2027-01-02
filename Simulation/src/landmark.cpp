// Where the landmarks stand, what they are, and what anyone will tell you about them.
// Every settlement has one of a kind no other settlement has, and from anywhere on the
// mainland there is one near enough to see.
#include "horizon/region.h"
#include <algorithm>

namespace hz {
namespace {
using LK = LandmarkKind;
size_t ix(int i) { return static_cast<size_t>(i); }
std::string compass(float dx, float dy) { const float ax = std::fabs(dx), ay = std::fabs(dy); const std::string ns = dy < 0 ? "north" : "south", ew = dx < 0 ? "west" : "east"; return ay > ax * 2.4f ? ns : ax > ay * 2.4f ? ew : ns + "-" + ew; }
std::string upper(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 32); return s; }
std::string family(const std::string& n) { return n.back() == 's' ? n : n.size() > 1 && n.back() == 'h' && (n[n.size() - 2] == 's' || n[n.size() - 2] == 'c') ? n + "es" : n + "s"; }

const char* const kKind[] = {"a ruined village", "a field of spears", "a beast's bones", "a hill shrine", "a watchtower",
  "a leaning peak", "stone needles", "a stone arch", "a great waterfall", "a giant tree", "a flat-topped hill", "a sea stack", "a fallen star", "a wood turned to stone", "steaming pools",
  "standing stones", "a stair to nowhere", "a buried giant", "a colossus", "a beacon tower", "a lone bell tower", "a great bridge", "a family tomb", "a wind harp", "a ruined tower with a light in it"};

// Names for what nobody built. What was built is named after somebody.
const char* const kNames[][8] = {
  {"the Crooked Horn", "the Widow", "Old Threadbare", "the Listener", "Cold Shoulder", "Stormhook", "the Last Tooth", "the Late King"},
  {"the Bone Comb", "the Seven Sisters", "the Pale Needles", "the Weaver's Rack", "the Whistling Row", "the Quills", "the Crowded Teeth", "the Tall Children"},
  {"Heaven's Gate", "the Eye of the Hill", "the Broken Ring", "the Open Door", "the Giant's Elbow", "the Sky Bridge", "the Hollow Moon", "the Keyhole"},
  {"the White Stair", "the Long Drop", "the Roaring Veil", "Bridesfall", "the Mist Mother", "Thunderwell", "the Silver Rope", "the Shouting Water"},
  {"the Elder", "the King's Oak", "Grandmother", "the Green Tower", "the Rooted One", "the Thousand Years", "the Nest", "Old Patience"},
  {"the Table", "the Anvil", "the High Pasture", "the Drum", "the Altar", "the Giant's Bench", "the Hat", "the Lonely Field"},
  {"the Lost Shepherd", "the Drowned Tower", "Gull's Finger", "the Sentry", "the Salt Wife", "the Sailor's Candle", "the Standing Wave", "the Stubborn One"},
  {"the Fallen Star", "the Black Guest", "the Night Stone", "the Cinder", "the Sleeping Ember", "Heaven's Nail", "the Heavy Moon", "the Stranger"},
  {"the Stone Wood", "the Silent Orchard", "the Petrified Mile", "the Red Forest", "the Wood That Stopped", "the Hard Grove", "the Unburnt Wood", "the Still Trees"},
  {"the Painted Steps", "the Steaming Stair", "the Kettles", "the Copper Pools", "the Warm Terraces", "the Giant's Bath", "the Salt Ladders", "the Bright Basins"},
  {"the Quiet Company", "the Nine Aunts", "the Parliament", "the Leaning Circle", "the Moon Ring", "the Dancers", "the Jury", "the Grey Wedding"},
  {"the Stair to Nothing", "the Unfinished Stair", "the Sky Steps", "the Hundred and One", "the Pilgrim's Mistake", "the Climb", "the Stair of Asking", "the Way Up"},
  {"the Open Hand", "the Sleeper", "the Buried King", "the Stone Face", "the Kneeling One", "the Drowned Giant", "the Dreamer", "the Patient Hand"}};
const char* const kBells[] = {"the Patient Bell", "the Drowned Bell", "the Thankful Bell", "the Cracked Bell", "the Night Bell", "the Counting Bell", "the Bell of Names", "the Late Bell"};
const char* const kHarps[] = {"the Widow's Harp", "the Grey Harp", "Old Moaner", "the Winter Harp", "the Hill Singer", "the Long Harp", "the Weeping Frame", "the Harp of Sorrows"};
const char* const kSpans[] = {"the Long Span", "the Ferryman's Grudge", "the Thirty Arches", "the Proud Bridge", "the High Crossing", "the Dry Walk", "the Stone Leap", "the Slow Bridge"};

// Seen from a long way off.
std::string afar(const Landmark& m, const std::string& who, const std::string& house) {
  const bool alike = (m.look >> 1) % 2 == 0;
  switch (m.kind) {
    case LK::Ruin: return alike ? "The broken walls of a village stand up out of the grass, and one chimney is still whole." : "A street with nobody in it. The roofs are down, and young birches stand in the rooms like tenants.";
    case LK::Spears: return alike ? "Spears stand point up along a green mound, hundreds of them, rusted as red as autumn. Somebody planted every one." : "A long green mound with torn banner poles all down its back, like the spine of something. The cloth is gone. The poles still lean the way the wind was blowing.";
    case LK::Bones: return m.look % 3 == 0 ? "Ribs taller than houses curve up out of the hillside. From far off they look like the frame of a ship nobody finished." : m.look % 3 == 1 ? "A skull with tusks as long as wagons lies on the slope with its mouth open, and the mouth is a cave." : "A ring of tall poles stands on the ridge, with a wolf's skull on the tallest, and what is left of a grey pelt still moving in the wind.";
    case LK::Rest: return alike ? "One small white building, alone on its rise, bright against whatever is behind it." : "A little white house under one crooked pine, with a lamp in the window that somebody keeps lit.";
    case LK::Watch: return alike ? "A square tower with half its battlements gone, black against the sky." : "A tower with a tree growing out of the top of it, so that it looks like a hand holding a flower.";
    case LK::Horn: return alike ? "One peak stands apart from the others, and leans, as if it were listening to something below." : "One peak rises over all the rest, split at the top, with a strip of sky showing through the split.";
    case LK::Needles: return alike ? "Thin towers of stone, crowded together like people waiting for news." : "A row of stone blades, set edge on, so thin that at noon they almost disappear.";
    case LK::Arch: return alike ? "A bow of bare rock with nothing under it but light." : "Two arches of red rock, one inside the other. For a few minutes every day the sun sits in the smaller one.";
    case LK::Falls: return alike ? "The river steps off the edge of the land. The mist stands higher than the cliff, and on a clear day it has colors in it." : "The river comes down in a dozen white threads, side by side, over a cliff as green as a bottle.";
    case LK::Elder: return alike ? "One tree, so much taller than the wood around it that the wood looks like its grass." : "One huge tree, as wide as it is high, with whole gardens growing along its branches.";
    case LK::Table: return alike ? "A hill with its top cut flat, and a little forest growing up there where nothing can graze it." : "A hill in stripes, red and white and red, with a top as level as a floor.";
    case LK::Stack: return alike ? "A pillar of rock standing out in the sea, white with birds." : "A tower of black rock standing in the surf, with one green field on top the size of a tablecloth.";
    case LK::SkyStone: return alike ? "A black stone the size of a temple, sitting in the middle of a perfectly round lake." : "A great round bowl in the ground, and at the bottom of it a black stone, cracked open, with something blue shining in the crack.";
    case LK::StoneWood: return alike ? "A wood without a single leaf, in any season. When the sun gets low it lights up red, all the way through." : "Hundreds of trunks lie where they fell, all pointing the same way, and every one of them is striped like agate.";
    case LK::Terraces: return alike ? "Steps of white and orange stone running down the slope, each one holding its own pool, with steam over all of it." : "A field of round pools, green and gold and a blue that looks painted, and a column of steam that goes up on the hour.";
    case LK::Ring: return alike ? "A ring of stones, each one taller than a house, all leaning a little inward." : "Two long rows of tall stones, walking away over the rise, as if they were on their way somewhere.";
    case LK::Stair: return alike ? "A stair of pale stone climbs out of the ground, turns once, and stops in the air." : "A doorway stands on its own at the top of forty steps. There is no wall. There is sky on both sides of the door.";
    case LK::Giant: return m.look % 3 == 0 ? "A stone hand, open, reaches out of the earth. A cart would fit on the palm." : m.look % 3 == 1 ? "A stone face as big as a barn lies on its side in the grass, with its eyes shut." : "Two stone knees and a shoulder stand out of the ground, and the rest of it is underneath.";
    case LK::Colossus: return m.ruined ? "A pair of stone legs as high as a cliff. The rest of " + who + " lies in pieces behind them." : who + ", cut from grey stone and as tall as a cliff, one hand out over the land.";
    case LK::Beacon: return m.ruined ? "A tall thin tower, split down one side, with an iron basket still hanging from the top." : "A tall thin tower with a fire at the top. At night it is the first star out.";
    case LK::Bell: return m.ruined ? "A bell tower with no town under it, and no bell in it any more." : "A bell tower, standing all by itself, with no town under it.";
    case LK::Span: return m.ruined ? "A bridge far bigger than the river needs, with its middle gone. The two ends still point at each other." : "A bridge of tall white arches, far bigger than the river needs.";
    case LK::Tomb: return m.ruined ? "A stepped hill of dressed stone, slumped at one corner, with trees growing from the ledges." : "A stepped hill of dressed stone, too even to be a hill, with one dark door. The " + family(house) + " are in it.";
    case LK::Spire: return alike ? "A tall ruined tower, standing out of the mist like a mast. The top is open to the sky. There is a light in it every night, and nobody lights it." : "A thin old tower with half its crown gone, taller than anything else in the Vale. At dusk a light comes on near the top. Nobody has gone in.";
    default: return m.ruined ? "A frame of black timber as high as a mast, with a few wires left in it." : "A frame of black timber as high as a mast, strung with wire. When the wind is right you hear it before you see it.";
  }
}
// Only for whoever walks all the way up to it.
std::string closer(const Landmark& m) {
  const int k = m.look % 2;
  switch (m.kind) {
    case LK::Ruin: return k ? "Someone has scratched the heights of four children into a doorpost. The marks stop at the same year." : "There are herbs still coming up in rows, where a garden was.";
    case LK::Spears: return k ? "Each shaft has a name cut into it. A few have been cut again, freshly, by somebody who still visits." : "A wren has nested inside a helmet, and does not think much of you.";
    case LK::Bones: return k ? "Children have painted small red hands along the lowest rib, year after year, each one a little higher." : "Moss has grown in the eye of the skull, and there are violets in the moss.";
    case LK::Rest: return k ? "There is a bowl of clean water on the step. Somebody walks out here every day to fill it." : "Hundreds of little knots of colored wool are tied to the railing, one for each person who got better.";
    case LK::Watch: return k ? "At the top there is a stone seat, worn into the shape of whoever sat in it." : "A game of nine stones is scratched into the floor of the guardroom. It is black's turn.";
    case LK::Horn: return k ? "Near the foot there is a cairn, and in the cairn a tin with a pencil and a list of names." : "From right underneath, it is not leaning at all. It is the ground that slopes.";
    case LK::Needles: return k ? "Every needle has a different note in the wind. Someone has numbered them in chalk." : "Between the two tallest there is a rope bridge as thin as a wrist, and it is newer than it ought to be.";
    case LK::Arch: return k ? "Swallows' nests line the whole underside, like a ceiling made of cups." : "If you stand exactly in the middle and whisper, you hear it come back from both sides.";
    case LK::Falls: return k ? "There is a dry ledge behind the water, with a bench on it, and two sets of initials on the bench." : "The pool at the bottom is full of coins, and none of them are from this century.";
    case LK::Elder: return k ? "There is a door in the trunk, a foot high, with a brass handle. It is locked." : "The bark is soft with pinned letters. The oldest have grown halfway into the wood.";
    case LK::Table: return k ? "The way up is a crack with steps cut in it, just wide enough for one careful goat." : "On top the grass is full of flowers you have not seen anywhere below.";
    case LK::Stack: return k ? "At low water you can see a ladder of iron rungs going up it, all the way." : "Something up there catches the sun at the same time every afternoon. It looks like a window.";
    case LK::SkyStone: return k ? "It is warm. It is the middle of the water, and it is warm." : "Nothing rusts near it. There is an old knife on the shore as bright as the day it was dropped.";
    case LK::StoneWood: return k ? "In one trunk there is a stone woodpecker, with its head drawn back." : "Under your boots the fallen leaves ring like coins.";
    case LK::Terraces: return k ? "Someone has left a towel folded on a rock, and a note asking for it to be left where it is." : "Each pool is a little warmer than the one below. The top one would cook an egg, and has.";
    case LK::Ring: return k ? "There is one gap in the ring, and a hole in the turf where a stone stood. The hole is fresh." : "In the very center the grass is worn away, the way it is in front of a door.";
    case LK::Stair: return k ? "The top step is worn as much as the bottom one." : "A dog will climb it as far as the turn, and no further.";
    case LK::Giant: return k ? "The stone has fingerprints. They are not carved. They just have them." : "Rain has filled one hollow, and small birds bathe there in turns.";
    case LK::Colossus: return k ? "The mason carved a mouse on the left boot, where nobody who paid for it would look." : "Between the feet there is a small door for whoever cleans it, and behind the door a broom.";
    case LK::Beacon: return k ? "The keeper's log goes back to the first night. Most entries say only \"clear\"." : "Halfway up there is a window with a cushion in it, facing away from everything it is meant to be watching.";
    case LK::Bell: return k ? "Names run round the inside, very small. You could read them only by standing where the ringer stood." : "The rope is new. Nobody will say who changes it.";
    case LK::Span: return k ? "Under the last arch there is a bed, a shelf, and a kettle, all very neat." : "Every mason signed their own arch. One of them signed it twice, and drew a heart.";
    case LK::Tomb: return k ? "Somebody still leaves bread by the door. It is today's." : "The carving over the door shows everyone who is inside, in order, and three blank places.";
    case LK::Spire: return k ? "The stair inside stops after nine steps. The light is a long way above that." : "Everything inside has fallen in. The floor has been swept.";
    default: return k ? "One string is much finer than the others. It is not wire. It is hair." : "There is a little box at the foot of it, with wax and spare wire, and a list of whose turn it is.";
  }
}
// What people believe about the ones that nobody built, or nobody remembers building. Neighbors do not agree.
const char* const kBelief[][3] = {
  {"It used to stand straight. It leaned over to hear a woman singing, and she never finished the song.", "There's a wind that goes round it the wrong way. Birds use it like a road.", "If it has a cap of cloud by breakfast, take a coat. That's all the magic there is in it."},
  {"They were people once, queuing for something. I never heard what.", "You count them on the way there and again on the way back. It's never the same.", "It's rain does that, and time. My father cut stone, he'd have told you the same."},
  {"Walk under it with somebody you mean to lie to, and see what happens.", "It's the handle, my grandmother said. Of what, she wouldn't say.", "One day it'll come down. Everyone has said that for five hundred years."},
  {"There's a house behind the water. I've seen the light.", "Couples go up there. They come back wet, and engaged.", "Throw in a coin and ask it something. It'll roar at you whatever you ask, so ask something easy."},
  {"It was a walking stick. Whoever it belonged to stuck it in the ground and sat down for a rest.", "Nobody cuts it. One man did, a long time ago, and it isn't him we're sorry for, it's his roof.", "It'll be there when I'm gone, and when you are. I find that restful."},
  {"That's where the giants ate. You can see there's nothing on it. They were tidy.", "There's sheep up there that nobody owns. How would they have got up?", "Good grass on top. A shame about the sides."},
  {"It's a shepherd who went in after a lamb. If you look at it in the evening you can see the lamb.", "Every boat gives it a wave. You don't have to. But every boat does.", "Eggs, that's what it's good for. If you've no fear, and no sense."},
  {"It came down in one night, my great-grandmother's people saw it. They say it was singing.", "Don't sleep beside it. You'll have somebody else's dreams.", "Iron, that's all. Good iron. But you won't find a smith who'll touch it."},
  {"The trees heard something so sad that they stopped.", "There was a fire, and somebody asked the wood not to burn. They didn't ask very carefully.", "Water did it. Slowly. Give it long enough, it'll do the same to you."},
  {"Something very big is asleep down there, and that's its breath.", "My knees say it's holy. I don't need a holy one to tell me.", "Don't drink it. Everyone says that, and everyone has a cousin who did."},
  {"They come closer together in winter. My uncle measured.", "It's a wedding party. They danced on past midnight and didn't stop when they were asked.", "Somebody wanted to know when to plant beans. I'd have used a stick."},
  {"It goes somewhere. Just not from this side.", "They were building up to ask a question. Then they got the answer, I suppose, and went home.", "It was a tower. Folk took the walls for barns, and nobody wanted the stairs."},
  {"He's not dead. Look at him. That's somebody having a rest.", "There's more of it underneath than there is on top, and I don't like to think about it.", "People made it, same as people make everything. Bigger people with more time."}};
}  // namespace

const char* landmarkKindName(LandmarkKind k) { return kKind[k < LK::Count ? static_cast<int>(k) : 0]; }

// Chooses and names them. It reads the land and the past, and changes neither.
struct Surveyor {
  Region& r; const RegionMap& map; const History& h; std::vector<Landmark>& out; Rng rng; int n;
  std::vector<uint8_t> road, main; std::vector<LK> given; int count[kLandmarkKinds] = {};
  Surveyor(Region& region, uint64_t seed) : r(region), map(region.map_), h(*region.history_), out(region.sights_->list), n(region.map_.n) {
    rng.s = seed; road.assign(ix(n * n), 0); main.assign(ix(n * n), 0); for (const Road& w : r.roads_) for (int32_t c : w.cells) road[ix(c)] = 1;
    std::vector<int> todo; for (const Site& s : r.sites_) { const int c = s.y * n + s.x; if (!main[ix(c)]) { main[ix(c)] = 1; todo.push_back(c); } }
    while (!todo.empty()) { const int c = todo.back(); todo.pop_back(); for (int k = 0; k < 4; ++k) { const int x = c % n + (k == 0) - (k == 1), y = c / n + (k == 2) - (k == 3); if (map.at(x, y) == Land::Sea || main[ix(y * n + x)]) continue; main[ix(y * n + x)] = 1; todo.push_back(y * n + x); } }
  }
  float gapFrom(int x, int y, int kind = -1) const { float d = 1e9f; for (const Landmark& m : out) if (kind < 0 || static_cast<int>(m.kind) == kind) { const float dx = static_cast<float>(m.x - x), dy = static_cast<float>(m.y - y); d = std::min(d, dx * dx + dy * dy); } return std::sqrt(d); }
  float toTown(int x, int y) const { float d = 1e9f; for (const Site& s : r.sites_) { const float dx = static_cast<float>(s.x - x), dy = static_cast<float>(s.y - y); d = std::min(d, std::sqrt(dx * dx + dy * dy) - (s.kind == SiteKind::City ? 1.6f : 0.0f)); } return d; }
  float high(int x, int y) const { return static_cast<float>(map.height[ix(clampi(y, 0, n - 1) * n + clampi(x, 0, n - 1))]); }
  float proud(int x, int y) const { float s = 0; for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) if (i || j) s += high(x + i * 3, y + j * 3); return clampf((high(x, y) - s / 8) / 20, -1, 1); }  // how far it stands above what is round it
  int around(int x, int y, int d, Land l) const { int c = 0; for (int j = -d; j <= d; ++j) for (int i = -d; i <= d; ++i) c += map.at(x + i, y + j) == l; return c; }
  float drop(int x, int y) const { float lo = 255, hi = 0; for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) if (map.at(x + i, y + j) == Land::River) { lo = std::min(lo, high(x + i, y + j)); hi = std::max(hi, high(x + i, y + j)); } return clampf((hi - lo) / 30, 0, 1); }

  // How well a kind suits a cell; below zero, it cannot stand there.
  float suits(LK k, int x, int y) const {
    const Land l = map.at(x, y); const bool open = l == Land::Plain || l == Land::Meadow, wood = l == Land::Forest, hill = l == Land::Hill, peak = l == Land::Mountain; const float up = proud(x, y);
    if (k == LK::Stack) return l == Land::Sea && around(x, y, 1, Land::Sea) < 9 ? 1.2f : -1.0f;
    if (l == Land::Sea || (l == Land::River) != (k == LK::Falls || k == LK::Span)) return -1;
    switch (k) {
      case LK::Horn: return peak ? 0.9f + up : -1.0f;
      case LK::Needles: return peak ? 0.5f + up * 0.4f : hill ? 0.8f + up * 0.4f : -1.0f;
      case LK::Arch: return hill ? 0.7f + up * 0.5f : (open || wood) && around(x, y, 1, Land::Sea) > 0 ? 1.1f : -1.0f;
      case LK::Falls: { const float d = drop(x, y); return d > 0.25f ? 0.7f + d * 0.8f : -1.0f; }
      case LK::Elder: return wood ? 0.4f + static_cast<float>(around(x, y, 2, Land::Forest)) * 0.028f : -1.0f;
      case LK::Table: return hill ? 0.7f + up * 0.6f : open && up > 0.1f ? 0.5f + up : -1.0f;
      case LK::SkyStone: return open ? 0.75f - up * 0.6f : -1.0f;
      case LK::StoneWood: return open || wood ? 0.5f : hill ? 0.4f : -1.0f;
      case LK::Terraces: return hill || (open && around(x, y, 2, Land::Hill) > 1) ? 0.75f : -1.0f;
      case LK::Ring: return open || hill ? 0.55f + up * 0.5f : -1.0f;
      case LK::Stair: return peak ? 0.3f : 0.55f + (wood ? 0.15f : 0.0f);
      case LK::Giant: return peak ? -1.0f : 0.55f + (around(x, y, 2, Land::Sea) > 0 ? 0.25f : 0.0f);
      default: break;
    }
    if (peak || toTown(x, y) > 15) return -1;  // people build within reach of home
    switch (k) {
      case LK::Colossus: return 0.6f + up * 0.4f + (around(x, y, 2, Land::Sea) + around(x, y, 2, Land::River) > 0 ? 0.3f : 0.0f);
      case LK::Beacon: return around(x, y, 2, Land::Sea) > 2 ? 1.1f : hill || up > 0.15f ? 0.7f + up * 0.5f : -1.0f;
      case LK::Bell: return open || wood ? 0.6f : -1.0f;
      case LK::Span: return 0.85f + drop(x, y) * 0.3f;
      case LK::Tomb: return open || hill ? 0.6f + up * 0.3f : -1.0f;
      case LK::Harp: return open || hill ? 0.5f + up * 0.6f : -1.0f;
      default: return -1;
    }
  }

  // The best new landmark within `far` cells of a place, or nothing.
  bool find(int cx, int cy, int from, int far, float apart, bool forTown, Landmark& m) {
    const uint64_t salt = rng.next(); float top = 0; bool ok = false;
    for (int y = std::max(6, cy - far); y <= std::min(n - 7, cy + far); ++y) for (int x = std::max(6, cx - far); x <= std::min(n - 7, cx + far); ++x) {
      const int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy); if (d2 > far * far || d2 < from * from || road[ix(y * n + x)] || toTown(x, y) < 1.9f || gapFrom(x, y) < apart) continue;
      const bool sea = map.at(x, y) == Land::Sea; bool ashore = main[ix(y * n + x)] != 0; if (sea) for (int k = 0; k < 9; ++k) ashore = ashore || main[ix((y + k / 3 - 1) * n + x + k % 3 - 1)] != 0;
      if (!ashore) continue;
      for (int q = static_cast<int>(LK::Horn); q < kLandmarkKinds; ++q) {
        const LK k = static_cast<LK>(q); float s = suits(k, x, y); if (s < 0) continue;
        if (forTown ? std::find(given.begin(), given.end(), k) != given.end() : gapFrom(x, y, q) < 24) continue;
        s += static_cast<float>(mix64(salt + static_cast<uint64_t>((y * n + x) * kLandmarkKinds + q)) >> 40) / 16777216.0f * 0.5f - static_cast<float>(count[q]) * 0.22f + 5;
        if (s > top) { top = s; ok = true; m.kind = k; m.x = static_cast<int16_t>(x); m.y = static_cast<int16_t>(y); }
      }
    }
    return ok;
  }

  bool named(const std::string& s) const { for (const Landmark& m : out) if (m.name == s) return true; for (const Site& t : r.sites_) if (t.name == s) return true; return false; }
  std::string pick(const char* const* list, const std::string& near, const char* plain) { const int first = rng.below(8); for (int k = 0; k < 8; ++k) if (!named(list[(first + k) % 8])) return list[(first + k) % 8]; return near + " " + plain; }
  int nearest(int x, int y) const { int b = 0; int d = 1 << 30; for (int i = 0; i < static_cast<int>(r.sites_.size()); ++i) { const int dx = r.sites_[ix(i)].x - x, dy = r.sites_[ix(i)].y - y; if (dx * dx + dy * dy < d) { d = dx * dx + dy * dy; b = i; } } return b; }

  // Somebody built it, for a reason that is in the chronicle.
  void builders(Landmark& m) {
    const int home = nearest(m.x, m.y); float top = -1; const Past* why = nullptr;
    for (const Past& e : h.events) {
      if (e.weight < 2 || e.year > h.to - 12) continue;
      const PastKind k = e.kind; bool fit = false; const bool person = e.who >= 0;
      switch (m.kind) {
        case LK::Colossus: fit = person && ((k == PastKind::Battle && e.shade % 2 == 0) || k == PastKind::Slain || k == PastKind::Saint || k == PastKind::Founded || k == PastKind::Crowned); break;
        case LK::Beacon: fit = k == PastKind::Siege || k == PastKind::Battle || k == PastKind::Razed || k == PastKind::Beast || k == PastKind::Peace; break;
        case LK::Bell: fit = k == PastKind::Plague || k == PastKind::GreatFire || k == PastKind::MineFall || k == PastKind::Famine || k == PastKind::Razed; break;
        case LK::Span: fit = k == PastKind::Flood || k == PastKind::Peace || k == PastKind::Crowned || k == PastKind::MadePeace; break;
        case LK::Tomb: fit = person && (k == PastKind::Crowned || k == PastKind::Battle || k == PastKind::Murder || k == PastKind::Duel); break;
        default: fit = k == PastKind::Murder || k == PastKind::Plague || k == PastKind::Battle || k == PastKind::MadePeace || k == PastKind::Famine || k == PastKind::Abandoned; break;
      }
      if (!fit) continue;
      float s = rng.unit() + (e.place == home ? 1.0f : 0.0f); for (const Landmark& o : out) if (o.event == e.id) s -= 2; if (s > top) { top = s; why = &e; }
    }
    int year = why ? why->year + 1 + rng.below(8) : h.from + 30 + rng.below(std::max(1, h.to - h.from - 60)); year = std::min(year, h.to - 4);
    const auto lived = [&](int q) { return q >= 0 && h.houses[ix(q)].since > 0 && h.houses[ix(q)].since <= year && (h.houses[ix(q)].gone == 0 || h.houses[ix(q)].gone >= year); };
    int house = why && lived(why->house) ? why->house : -1;
    if (house < 0) { float best = -1; for (int q = 0; q < static_cast<int>(h.houses.size()); ++q) if (lived(q)) { const float s = rng.unit() + (h.houses[ix(q)].seat == home ? 0.8f : 0.0f) + clampf(h.houses[ix(q)].standing * 0.03f, 0, 0.6f); if (s > best) { best = s; house = q; } } }
    m.year = static_cast<int16_t>(year); m.house = static_cast<int16_t>(house); m.event = why ? why->id : -1; m.figure = m.kind == LK::Colossus || m.kind == LK::Tomb ? (why ? why->who : house >= 0 ? h.houses[ix(house)].founder : -1) : -1;
    if (m.kind == LK::Tomb && m.figure >= 0) m.house = h.figures[ix(m.figure)].house;
    m.ruined = rng.chance(clampf(static_cast<float>(h.to - year - 40) / 320, 0.04f, 0.6f));
  }
  void add(Landmark m, int town, int reach) {
    m.id = static_cast<int32_t>(out.size()); m.town = static_cast<int16_t>(town); m.look = static_cast<uint8_t>(rng.below(256)); const std::string near = r.sites_[ix(nearest(m.x, m.y))].name;
    if (raised(m.kind)) {
      builders(m); const std::string who = m.figure >= 0 ? h.figures[ix(m.figure)].given : near, fam = m.house >= 0 ? h.houses[ix(m.house)].name : near;
      switch (m.kind) {
        case LK::Colossus: m.name = m.figure >= 0 && m.look % 2 ? "Great " + who : who + " in Stone"; break;
        case LK::Beacon: m.name = m.look % 2 ? near + " Light" : "the " + near + " Beacon"; break;
        case LK::Tomb: m.name = m.look % 2 ? "the " + fam + " Barrow" : "the House of the " + family(fam); break;
        case LK::Bell: m.name = pick(kBells, near, "Bell"); break;
        case LK::Span: m.name = pick(kSpans, near, "Span"); break;
        default: m.name = pick(kHarps, near, "Harp"); break;
      }
    } else { static const char* const plain[] = {"Horn", "Needles", "Arch", "Falls", "Elder", "Table", "Stack", "Star", "Stone Wood", "Pools", "Stones", "Stair", "Giant"}; const int q = static_cast<int>(m.kind) - static_cast<int>(LK::Horn); m.name = pick(kNames[q], near, plain[q]); m.ruined = false; }
    for (int k = 2; named(m.name); ++k) { static const char* const more[] = {"the Lesser", "the Far", "the Old", "the Other"}; const std::string base = m.name.rfind("the ", 0) == 0 ? m.name.substr(4) : m.name; m.name = k < 6 ? std::string(more[k - 2]) + " " + base : base + " " + std::to_string(k); }
    m.reach = static_cast<uint8_t>(std::max(reach, m.kind == LK::Horn || m.kind == LK::Colossus || m.kind == LK::Beacon || m.kind == LK::Elder || m.kind == LK::Falls || m.kind == LK::Table ? 1 : 0));
    ++count[static_cast<int>(m.kind)]; out.push_back(m);
  }

  // The one in the first view anyone has of the Vale: on a rise, a short walk out from the city.
  void spire() {
    const Site& s = r.sites_[0]; float top = -1e9f; Landmark m; m.kind = LK::Spire;
    for (int far = 9; far < n && top < -1e8f; far += 6) for (int y = std::max(6, s.y - far); y <= std::min(n - 7, s.y + far); ++y) for (int x = std::max(6, s.x - far); x <= std::min(n - 7, s.x + far); ++x) {
      const Land l = map.at(x, y); if (!main[ix(y * n + x)] || road[ix(y * n + x)] || l == Land::Sea || l == Land::River || l == Land::Mountain || toTown(x, y) < 3 || gapFrom(x, y) < 3) continue;
      const float v = proud(x, y) * 2 + high(x, y) * 0.01f - (l == Land::Forest ? 0.7f : 0.0f) + (around(x, y, 2, Land::Forest) > 3 ? 0.2f : 0.0f) - std::fabs(toTown(x, y) - 5) * 0.12f; if (v > top) { top = v; m.x = static_cast<int16_t>(x); m.y = static_cast<int16_t>(y); }
    }
    if (top < -1e8f) return;
    m.id = static_cast<int32_t>(out.size()); m.name = lore::kSpire; m.ruined = true; m.reach = 2; m.town = 0; m.look = static_cast<uint8_t>(rng.below(256)); ++count[static_cast<int>(LK::Spire)]; out.push_back(m); given.push_back(LK::Spire);
  }

  void survey() {
    for (const Mark& k : h.marks) { Landmark m; m.id = static_cast<int32_t>(out.size()); m.kind = static_cast<LK>(k.kind); m.name = k.name; m.x = k.x; m.y = k.y; m.event = k.event; m.ruined = k.kind == MarkKind::Ruin || k.kind == MarkKind::Fort; m.look = static_cast<uint8_t>(rng.below(256)); if (k.kind == MarkKind::Lair && k.event >= 0) m.look = static_cast<uint8_t>(m.look / 6 * 3 + h.events[ix(k.event)].shade % 3);
      m.reach = k.kind == MarkKind::Fort ? 1 : 0; ++count[static_cast<int>(m.kind)]; out.push_back(m); }
    spire();
    // A few that can be seen from half the region, well apart, each a different kind.
    for (int k = 0, tries = 0; k < 5 && tries < 60; ++tries) {
      const int x = rng.between(12, n - 13), y = rng.between(12, n - 13); if (!main[ix(y * n + x)]) continue; bool far = true; for (const Landmark& m : out) far = far && (m.reach < 2 || std::abs(m.x - x) + std::abs(m.y - y) > 42);
      Landmark m; if (far && find(x, y, 0, 9, 4, false, m) && count[static_cast<int>(m.kind)] == 0) { add(m, -1, 2); ++k; }
    }
    // One for every settlement, of a kind no other settlement has.
    for (int i = 0; i < static_cast<int>(r.sites_.size()); ++i) {
      if (i == 0 && count[static_cast<int>(LK::Spire)]) continue;
      const Site& s = r.sites_[ix(i)]; int best = -1; float d = 5.1f;
      for (const Landmark& m : out) { if (m.kind == LK::Ruin || m.kind == LK::Spears || m.town >= 0 || std::find(given.begin(), given.end(), m.kind) != given.end()) continue; const float dx = static_cast<float>(m.x - s.x), dy = static_cast<float>(m.y - s.y), q = std::sqrt(dx * dx + dy * dy); if (q < d) { d = q; best = m.id; } }
      if (best >= 0) { out[ix(best)].town = static_cast<int16_t>(i); given.push_back(out[ix(best)].kind); continue; }
      for (int far = 5; far <= 11; far += 2) { Landmark m; if (find(s.x, s.y, s.kind == SiteKind::City ? 4 : 2, far, far < 8 ? 3.0f : 2.0f, true, m)) { add(m, i, 1); given.push_back(m.kind); break; } }
    }
    // And then wherever there is still nothing to walk towards.
    std::vector<float> d(ix(n * n), 1e9f); size_t done = 0; std::vector<uint8_t> hopeless(ix(n * n), 0);
    for (int guard = 0; guard < 400; ++guard) {
      for (; done < out.size(); ++done) for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) { const float dx = static_cast<float>(x - out[done].x), dy = static_cast<float>(y - out[done].y); float& q = d[ix(y * n + x)]; q = std::min(q, dx * dx + dy * dy); }
      int at = -1; float most = 100; for (int c = 0; c < n * n; ++c) if (main[ix(c)] && !hopeless[ix(c)] && d[ix(c)] > most) { most = d[ix(c)]; at = c; }
      if (at < 0) break;
      Landmark m; if (find(at % n, at / n, 0, 5, 3, false, m)) add(m, -1, 0); else hopeless[ix(at)] = 1;
    }
  }
};

void Region::raiseLandmarks(uint64_t seed) { sights_ = std::make_unique<Sights>(); Surveyor(*this, mix64(seed ^ 0x534b594cULL)).survey(); for (auto& t : towns_) t->sights_ = sights_.get(); }

std::vector<int32_t> Region::inSight(Vec2 cell) const {
  std::vector<std::pair<float, int32_t>> l; for (const Landmark& m : sights_->list) { const float dx = static_cast<float>(m.x) + 0.5f - cell.x, dy = static_cast<float>(m.y) + 0.5f - cell.y, d = std::sqrt(dx * dx + dy * dy); if (d <= landmarkReach(m.reach)) l.push_back({d, m.id}); }
  std::sort(l.begin(), l.end()); std::vector<int32_t> out; for (const auto& q : l) out.push_back(q.second); return out;
}
std::string Region::landmarkText(int id) const {
  if (id < 0 || id >= static_cast<int>(sights_->list.size())) return "";
  const Landmark& m = sights_->list[ix(id)]; const History& h = *history_; if (m.kind == LK::Spire && vigil_->stage != SpireStage::Lit) return spireLook(m.seen);
  std::string s = afar(m, m.figure >= 0 ? h.figures[ix(m.figure)].given : "Somebody", m.house >= 0 ? h.houses[ix(m.house)].name : "builder"); if (m.seen) s += " " + closer(m); return s;
}
std::string Region::landmarkPast(int id) const {
  if (id < 0 || id >= static_cast<int>(sights_->list.size())) return "";
  const Landmark& m = sights_->list[ix(id)]; const History& h = *history_;
  if (!raised(m.kind)) return landsOwn(m.kind) ? "Nobody made it." : m.kind >= LK::Ring ? "Nobody knows who made it. It was here before " + h.places[0].name + "." : "";
  std::string s = (m.house >= 0 ? "Raised by the " + family(h.houses[ix(m.house)].name) + " in the year " : std::string("Raised in the year ")) + std::to_string(m.year); if (m.event >= 0) s += ", after " + h.whyIt(h.events[ix(m.event)]); return s + ".";
}
int Region::landmarkMinutes(int id) const {
  if (player_ < 0 || id < 0 || id >= static_cast<int>(sights_->list.size())) return -1;
  const Landmark& m = sights_->list[ix(id)]; const Site& s = sites_[ix(player_)];
  const float dx = static_cast<float>(m.x - s.x), dy = static_cast<float>(m.y - s.y); return trek(static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm * 19) + 10);
}

DeedResult Region::visitLandmark(int id, Id with) {
  sync(); const int mins = landmarkMinutes(id); if (mins < 0) return {false, "There is nothing there."};
  if (outside_) return {false, "Set out from a town."};
  if (depths_->inside >= 0) return {false, "Not from in here."};
  if (wilds_->facing >= 0) return {false, facingText()};
  if (mins > 720) return {false, "That is more than a day's walk. Get closer first."};
  Town& c = at(player_); const Id me = c.player_; if (c.P(me).injury > 0.6f) return {false, "You are too badly hurt to go anywhere."};
  std::string friendly;
  if (with >= 0) {
    if (with >= static_cast<Id>(c.people_.size()) || with == me) return {false, "There is nobody to ask."};
    const Person& q = c.P(with); friendly = q.given; const Rel* k = c.findRel(with, me); if (!q.inTown || q.visitor || !canGo(player_, q) || c.age(q) < 12) return {false, friendly + " can't come."};
    if (c.asleep(q)) return {false, friendly + " is asleep."};
    if (q.act.kind == Act::Work && q.arriveT <= now_) return {false, friendly + " is working. Ask again later."};
    if (!k || k->affection < 14) return {false, "\"All that way?\" says " + friendly + ". \"With you?\""};
    if (mins > 240) return {false, "\"It's too far for me,\" says " + friendly + ". \"I'd have to be back.\""};
    depart(player_, with, Why::Friend);
  }
  Landmark& m = sights_->list[ix(id)]; const bool first = m.seen == 0; leaveTown(); advance(mins); m.seen = 1; const int hour = static_cast<int>(now_ % kDay) / 60;
  std::string s = landmarkText(id); if (hour >= 21 || hour < 5) s = "You find it by its shape against the stars. " + s; advance(30);
  { Person& p = c.P(me); p.joy = clampf(p.joy + (first ? 22.0f : 8.0f), 0, 100); p.mood = clampf(p.mood + (first ? 10.0f : 4.0f), -100, 100); }
  if (with >= 0 && c.P(with).alive) {
    Person& q = c.P(with); for (int k = 0; k < 2; ++k) { Rel& v = c.rel(k ? me : with, k ? with : me); v.affection = clampf(v.affection + (first ? 9.0f : 4.0f), -100, 100); v.trust = clampf(v.trust + 5, -100, 100); v.familiarity = clampf(v.familiarity + 8, 0, 100); if (q.partner == me) v.attraction = clampf(v.attraction + 4, 0, 100); v.lastMetDay = c.today(); }
    q.joy = clampf(q.joy + 18, 0, 100); q.social = clampf(q.social + 30, 0, 100); s += " " + friendly + " says, \"" + c.landmarkStory(q, id) + "\"" + (q.partner == me ? " Then neither of you says anything for a while, and it is a good while." : "");
  }
  if (const DeedResult got = glean(id); got.ok) s += " " + got.text;
  advance(mins); enterTown(player_); if (with >= 0) homecome(player_, with); watchPlayer(); return {true, s};
}

// What this person has to say about one of them.
std::string Town::landmarkStory(const Person& p, int id) const {
  if (!sights_ || !past_ || id < 0 || id >= static_cast<int>(sights_->list.size())) return "I couldn't tell you.";
  const Landmark& m = sights_->list[ix(id)]; const History& h = *past_; const uint64_t w = mix64(static_cast<uint64_t>(p.soul) * 977u + static_cast<uint64_t>(id));
  if (raised(m.kind)) {
    const std::string fam = m.house >= 0 ? family(h.houses[ix(m.house)].name) : "somebody", whom = m.figure >= 0 ? h.nameOf(m.figure) : "", why = m.event >= 0 ? h.whyIt(h.events[ix(m.event)]) : ""; const bool ours = m.house >= 0 && (p.house == m.house || familyIndex(p.born) == m.house), sore = !ours && m.house >= 0 && p.house >= 0 && h.grudge(p.house, m.house) > 35;
    if (age(p) < 12) return m.kind == LK::Colossus ? "It turns its head at night. I haven't seen it. But I've seen that it's moved." : m.kind == LK::Tomb ? "If you put your ear on the door you can hear them having dinner." : "I'm going to climb it when I'm ten.";
    std::string s = ours ? "My family put that up, in the year " + std::to_string(m.year) + "." : sore ? "The " + fam + " put that up, and they've never let anybody forget it." : "The " + fam + " put that up, in the year " + std::to_string(m.year) + ".";
    if (m.kind == LK::Colossus && !whom.empty()) s += " It's " + whom + "." + (w % 3 == 0 ? " They say the nose is wrong." : w % 3 == 1 ? " People touch the foot for luck before a journey." : "");
    if (!why.empty()) s += m.kind == LK::Bell ? " It was after " + why + ". They rang it once for everyone who died." : m.kind == LK::Beacon ? " After " + why + ", nobody wanted to be surprised again." : m.kind == LK::Harp ? " It was " + why + " that did it. They wanted something that would go on crying after they'd stopped." : m.kind == LK::Span ? " It was after " + why + ", and they wanted it to be the last time anybody was cut off." : " That was after " + why + ".";
    if (m.ruined) s += w % 2 ? " Nobody has the money to mend it." : " I like it better broken, if I'm honest.";
    return s;
  }
  if (m.kind < LK::Horn) return m.event >= 0 && age(p) >= 12 ? "That's from " + h.whyIt(h.events[ix(m.event)]) + ". You don't forget it, with that standing there." : "You're not meant to go there. I've been twice.";
  if (m.kind == LK::Spire) {
    if (vigil_ && !vigil_->lit()) return age(p) < 12 ? "It's broken. Nobody will say who broke it." : w % 2 ? "I used to steer by it. Now I steer by where I remember it being." : "Nobody ever lit it. So nobody knows how you'd go about it.";
    if (vigil_ && vigil_->stage == SpireStage::Relit) return age(p) < 12 ? "It went out, and then it came back. I think it was asleep." : w % 2 ? "It went out once. I'll tell my grandchildren that, and they won't believe me." : "It's lit. I check, now. I never used to check.";
    if (age(p) < 12) return w % 2 ? "A lady lights it. She's been dead for ages. I've seen her, but only the edge." : "We dared each other to touch the door. I touched it. It was warm.";
    const char* const s[] = {"Nobody lights it. I sat up and watched once. Nobody went in, and then it was lit.", "My cousin slept at the foot of it for a bet. Heard feet on the stairs all night. There aren't any stairs.", "The temple says it isn't one of their lamps. They don't like being asked.", "Carters steer by it. It's never once gone out. I try not to wonder about the night it does."}; return s[w % 4];
  }
  const int turn = static_cast<int>(w % 3); return kBelief[static_cast<int>(m.kind) - static_cast<int>(LK::Horn)][age(p) < 12 && turn == 2 ? 0 : turn];
}
std::string Town::sightTalk(const Person& p) const {
  if (!sights_ || sights_->list.empty()) return "Worth seeing? You're looking at it.";
  const uint64_t w = mix64(static_cast<uint64_t>(p.soul) * 389u + static_cast<uint64_t>(today() / 9)); const Landmark* mine = nullptr; std::vector<std::pair<float, const Landmark*>> near;
  for (const Landmark& m : sights_->list) { if (m.town == index_) mine = &m; const float dx = static_cast<float>(m.x) + 0.5f - homeCell_.x, dy = static_cast<float>(m.y) + 0.5f - homeCell_.y; near.push_back({std::sqrt(dx * dx + dy * dy) / (1.0f + 0.7f * static_cast<float>(m.reach)), &m}); }
  std::sort(near.begin(), near.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second->id < b.second->id; });
  const Landmark& m = mine && w % 5 < 2 ? *mine : *near[static_cast<size_t>((w >> 8) % std::min<size_t>(5, near.size()))].second; const float dx = static_cast<float>(m.x) + 0.5f - homeCell_.x, dy = static_cast<float>(m.y) + 0.5f - homeCell_.y; const int km = static_cast<int>(std::sqrt(dx * dx + dy * dy) * kCellKm + 0.5f);
  return (&m == mine ? upper(m.name) + ", " + (p.visitor ? "of course. You can see it from here. " : ((w >> 16) % 4 == 0 ? "of course. It's how you know you're nearly home. " : (w >> 16) % 4 == 1 ? "for a start. I see it every morning, and I still look. " : (w >> 16) % 4 == 2 ? "naturally. Nobody else has one. " : "if you haven't been. Everybody walks out there once. ")) : "Go and look at " + m.name + ", " + (km < 2 ? "just" : std::to_string(km) + " km") + " " + compass(dx, dy) + " of here. ") + landmarkStory(p, m.id);
}

bool Region::sightsSound() const {
  const std::vector<Landmark>& l = sights_->list; const History& h = *history_; if (l.size() < h.marks.size() || l.size() > 2000) return false; const auto in = [](int v, size_t n) { return v >= -1 && v < static_cast<int>(n); };
  for (size_t i = 0; i < l.size(); ++i) { const Landmark& m = l[i]; if (m.id != static_cast<int32_t>(i) || m.kind >= LK::Count || (i < h.marks.size() && m.kind != static_cast<LK>(h.marks[i].kind)) || m.x < 0 || m.y < 0 || m.x >= map_.n || m.y >= map_.n || m.reach > 2 || !in(m.house, h.houses.size()) || !in(m.figure, h.figures.size()) || !in(m.event, h.events.size()) || !in(m.town, sites_.size())) return false; }
  return true;
}

}  // namespace hz
