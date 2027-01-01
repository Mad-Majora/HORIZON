// The physical town: terrain, streets, buildings, rooms, furniture and walking routes.
#include "horizon/town.h"
#include <algorithm>

namespace hz {
namespace {

const int kDx[8] = {1, 0, -1, 0, 1, -1, -1, 1};
const int kDy[8] = {0, 1, 0, -1, 1, 1, -1, -1};

int stepCost(Tile t) {
  switch (t) {
    case Tile::Road: case Tile::Paving: case Tile::Bridge: return 10;
    case Tile::Yard: return 13;
    case Tile::Grass: case Tile::Pasture: case Tile::Grave: return 22;
    case Tile::Crop: return 26;
    case Tile::Tree: return 34;
    default: return 0;  // blocked
  }
}

void paint(TownMap& m, int x, int y, int r, Tile t) {
  for (int j = 0; j < r; ++j)
    for (int i = 0; i < r; ++i) {
      int px = x + i - r / 2, py = y + j - r / 2;
      Tile was = m.at(px, py);
      m.set(px, py, was == Tile::Water || was == Tile::Bridge ? Tile::Bridge : t);
    }
}

// A slightly wandering street between two points.
void street(TownMap& m, Rng& rng, int x0, int y0, int x1, int y1, int width) {
  float n = static_cast<float>(std::max(std::abs(x1 - x0), std::abs(y1 - y0)));
  float bend = rng.range(-3.5f, 3.5f), bend2 = rng.range(-1.5f, 1.5f);
  bool horizontal = std::abs(x1 - x0) >= std::abs(y1 - y0);
  for (float i = 0; i <= n; i += 0.5f) {
    float k = i / n, arch = 4 * k * (1 - k), s = arch * (1 - 2 * k) * 2.5f;
    float off = arch * bend + s * bend2;
    float x = static_cast<float>(x0) + static_cast<float>(x1 - x0) * k + (horizontal ? 0 : off);
    float y = static_cast<float>(y0) + static_cast<float>(y1 - y0) * k + (horizontal ? off : 0);
    paint(m, static_cast<int>(std::floor(x + 0.5f)), static_cast<int>(std::floor(y + 0.5f)), width, Tile::Road);
  }
}

struct Spec { PlaceKind kind; int w, d; int cx, cy; float spread; };

}  // namespace

Id Town::addPlace(PlaceKind k, int tx, int ty, int tw, int th, int facing, Rng& rng) {
  places_.emplace_back();
  Place& pl = places_.back();
  pl.id = static_cast<Id>(places_.size()) - 1;
  pl.kind = k; pl.tx = tx; pl.ty = ty; pl.tw = tw; pl.th = th;
  pl.facing = static_cast<int8_t>(facing);
  pl.outdoor = k >= PlaceKind::Square;
  if (pl.outdoor) { pl.doorX = tx + tw / 2; pl.doorY = ty + th / 2; return pl.id; }
  switch (facing) {
    case 0: pl.doorX = tx + tw / 2; pl.doorY = ty + th; break;
    case 1: pl.doorX = tx - 1; pl.doorY = ty + th / 2; break;
    case 2: pl.doorX = tx + tw / 2; pl.doorY = ty - 1; break;
    default: pl.doorX = tx + tw; pl.doorY = ty + th / 2; break;
  }
  buildInterior(pl, rng);
  return pl.id;
}

void Town::buildInterior(Place& pl, Rng& rng, const Plan* plan) {
  const float X0 = static_cast<float>(pl.tx) * kTile, Y0 = static_cast<float>(pl.ty) * kTile;
  const float X1 = X0 + static_cast<float>(pl.tw) * kTile, Y1 = Y0 + static_cast<float>(pl.th) * kTile;
  const bool ns = pl.facing == 0 || pl.facing == 2;
  const float W = ns ? X1 - X0 : Y1 - Y0, D = ns ? Y1 - Y0 : X1 - X0;  // width along the front, depth
  // Local (u along the front, v inward from the front door) to world.
  auto world = [&](float u, float v) -> Vec2 {
    switch (pl.facing) {
      case 0: return {X0 + u, Y1 - v};
      case 1: return {X0 + v, Y0 + u};
      case 2: return {X1 - u, Y0 + v};
      default: return {X1 - v, Y1 - u};
    }
  };
  struct LocalRoom { float u, v, w, d; };
  std::vector<LocalRoom> local;
  auto rectTo = [&](float u, float v, float w, float d, float& x, float& y, float& rw, float& rh) {
    Vec2 a = world(u, v), b = world(u + w, v + d);
    x = std::min(a.x, b.x); y = std::min(a.y, b.y); rw = std::fabs(a.x - b.x); rh = std::fabs(a.y - b.y);
  };
  auto addRoom = [&](RoomKind k, int fl, float u, float v, float w, float d) -> int16_t {
    Room r{}; r.kind = k; r.floor = static_cast<int8_t>(fl);
    rectTo(u, v, w, d, r.x, r.y, r.w, r.h);
    pl.rooms.push_back(r); local.push_back({u, v, w, d});
    return static_cast<int16_t>(pl.rooms.size() - 1);
  };
  auto addDoor = [&](int fl, float u, float v, int16_t a, int16_t b) {
    Vec2 p = world(u, v); pl.doors.push_back({static_cast<int8_t>(fl), p.x, p.y, a, b});
  };
  auto addFurn = [&](FurnKind k, int16_t room, float u, float v, float w, float d) {
    const LocalRoom& r = local[static_cast<size_t>(room)];
    u = clampf(u, r.u + 0.15f, r.u + r.w - w - 0.15f); v = clampf(v, r.v + 0.15f, r.v + r.d - d - 0.15f);
    Furn f{}; f.kind = k; f.room = room; rectTo(u, v, w, d, f.x, f.y, f.w, f.h);
    pl.furniture.push_back(f);
  };
  // One floor: a front room across the building, and the rest in a row behind it.
  auto floorPlan = [&](int fl, RoomKind front, const std::vector<RoomKind>& back, float frontDepth) -> int16_t {
    if (back.empty()) return addRoom(front, fl, 0, 0, W, D);
    int16_t f = addRoom(front, fl, 0, 0, W, frontDepth);
    float u = 0, each = W / static_cast<float>(back.size());
    for (RoomKind k : back) {
      int16_t r = addRoom(k, fl, u, frontDepth, each, D - frontDepth);
      addDoor(fl, u + each * 0.5f, frontDepth, f, r);
      u += each;
    }
    return f;
  };
  auto linkFloors = [&](int lowerFloor, int16_t lower, int16_t upper) {
    Vec2 p = world(0.9f, 1.0f); pl.stairs.push_back({static_cast<int8_t>(lowerFloor), p.x, p.y, lower, upper});
  };

  using R = RoomKind;
  int bedrooms = std::max(1, std::min(4, static_cast<int>(W / 3.2f)));
  std::vector<R> beds(static_cast<size_t>(bedrooms), R::Bedroom);
  int16_t ground = 0;
  const float half = D * 0.55f, strip = 2.2f;
  auto upper = [&](const std::vector<R>& rooms) {
    int16_t f = floorPlan(1, R::Landing, rooms, strip);
    linkFloors(0, ground, f); pl.floors = 2;
  };
  auto cellar = [&](R k) {
    int16_t f = floorPlan(-1, k, {}, D);
    linkFloors(-1, f, ground); pl.cellar = true;
  };
  std::vector<Chamber> use;  // what the owner wants each room for, when it is their own design
  switch (pl.kind) {
    case PlaceKind::House:
      if (plan) {
        const auto rooms = [&](const std::vector<Chamber>& l) { std::vector<R> out; for (Chamber c : l) out.push_back(c == Chamber::Bedroom ? R::Bedroom : c == Chamber::Kitchen ? R::Kitchen : c == Chamber::Storeroom ? R::Storeroom : c == Chamber::Study ? R::Office : c == Chamber::GuestRoom ? R::GuestRoom : R::Workshop); return out; };
        ground = floorPlan(0, R::MainRoom, rooms(plan->ground), half); use.assign(1, Chamber::Count); use.insert(use.end(), plan->ground.begin(), plan->ground.end());
        if (!plan->upper.empty()) { upper(rooms(plan->upper)); use.push_back(Chamber::Count); use.insert(use.end(), plan->upper.begin(), plan->upper.end()); }
        if (plan->cellar) cellar(R::Cellar);
      } else if (pl.tw * pl.th >= 16) {
        ground = floorPlan(0, R::MainRoom, {R::Kitchen, R::Storeroom}, half); upper(beds);
        if (rng.chance(0.3f)) cellar(R::Cellar);
      } else {
        ground = floorPlan(0, R::MainRoom, {R::Bedroom, R::Bedroom}, half);
      }
      break;
    case PlaceKind::Tavern: ground = floorPlan(0, R::Taproom, {R::Kitchen, R::Storeroom}, D * 0.62f);
      upper(std::vector<R>(static_cast<size_t>(std::max(2, static_cast<int>(W / 3.0f))), R::GuestRoom)); cellar(R::Cellar); break;
    case PlaceKind::Temple: ground = floorPlan(0, R::Nave, {R::Vestry, R::Office}, D * 0.74f); cellar(R::Cellar); break;
    case PlaceKind::Watch: ground = floorPlan(0, R::GuardRoom, {R::Office, R::Storeroom}, half);
      upper({R::Bedroom, R::Bedroom}); { int16_t f = floorPlan(-1, R::Cellar, {R::Cell, R::Cell, R::Cell}, D * 0.45f); linkFloors(-1, f, ground); pl.cellar = true; } break;
    case PlaceKind::Hall: ground = floorPlan(0, R::CouncilHall, {R::Office, R::Office}, D * 0.6f); upper({R::Office, R::Storeroom, R::Office}); break;
    case PlaceKind::School: ground = floorPlan(0, R::Classroom, {R::Office, R::Storeroom}, D * 0.68f); break;
    case PlaceKind::Apothecary: ground = floorPlan(0, R::ShopFloor, {R::Workshop, R::Sickroom}, half); upper({R::Storeroom, R::Office}); break;
    case PlaceKind::Farm: case PlaceKind::Pasture: case PlaceKind::Woodcutter: case PlaceKind::Mine: case PlaceKind::Builder:
      ground = floorPlan(0, R::Workshop, {R::Storeroom, R::Office}, D * 0.6f); break;
    case PlaceKind::Mill: ground = floorPlan(0, R::Workshop, {R::Storeroom}, D * 0.6f); upper({R::Storeroom}); break;
    default: ground = floorPlan(0, R::ShopFloor, {R::Workshop, R::Storeroom}, half); upper({R::Storeroom, R::Office}); break;
  }
  // Front door.
  float du = 0;
  const float dx = (static_cast<float>(pl.doorX) + 0.5f) * kTile, dy = (static_cast<float>(pl.doorY) + 0.5f) * kTile;
  switch (pl.facing) { case 0: du = dx - X0; break; case 1: du = dy - Y0; break; case 2: du = X1 - dx; break; default: du = Y1 - dy; break; }
  addDoor(0, du, 0, ground, -1);

  // Furnish every room for what happens in it.
  for (size_t i = 0; i < pl.rooms.size(); ++i) {
    const LocalRoom r = local[i];
    const int16_t id = static_cast<int16_t>(i);
    const float bu = r.u + r.w, bv = r.v + r.d;
    using F = FurnKind;
    switch (pl.rooms[i].kind) {
      case R::MainRoom:
        addFurn(F::Hearth, id, bu - 0.9f, r.v + r.d * 0.3f, 0.7f, 1.6f);
        addFurn(F::Table, id, r.u + r.w * 0.38f, r.v + r.d * 0.42f, 2.0f, 1.0f);
        addFurn(F::Shelf, id, bu - 2.4f, bv - 0.6f, 1.2f, 0.4f); break;
      case R::Kitchen:
        addFurn(F::Oven, id, r.u, bv - 1.2f, 1.1f, 1.0f); addFurn(F::Workbench, id, bu - 1.8f, bv - 0.8f, 1.6f, 0.6f);
        addFurn(F::Barrel, id, bu - 0.8f, r.v + 0.2f, 0.6f, 0.6f); break;
      case R::Bedroom:
        addFurn(F::DoubleBed, id, r.u, bv - 2.1f, 1.5f, 2.0f);
        if (r.w > 3.0f) addFurn(F::Bed, id, bu - 1.0f, bv - 2.1f, 0.9f, 2.0f);
        addFurn(F::Chest, id, bu - 1.0f, r.v + 0.2f, 0.9f, 0.5f); break;
      case R::GuestRoom: addFurn(F::Bed, id, r.u, bv - 2.1f, 0.9f, 2.0f); addFurn(F::Bed, id, bu - 1.0f, bv - 2.1f, 0.9f, 2.0f); break;
      case R::Landing: addFurn(F::Chest, id, bu - 1.0f, r.v + 0.2f, 0.9f, 0.5f); break;
      case R::ShopFloor: case R::Sickroom:
        if (pl.rooms[i].kind == R::Sickroom) { addFurn(F::Bed, id, r.u, bv - 2.1f, 0.9f, 2.0f); addFurn(F::Bed, id, bu - 1.0f, bv - 2.1f, 0.9f, 2.0f); break; }
        addFurn(F::Counter, id, r.u + r.w * 0.3f, bv - 1.6f, r.w * 0.5f, 0.6f); addFurn(F::Shelf, id, bu - 0.6f, r.v + 0.4f, 0.45f, 1.8f); break;
      case R::Taproom:
        addFurn(F::Counter, id, r.u + r.w * 0.35f, bv - 1.5f, r.w * 0.45f, 0.6f); addFurn(F::Hearth, id, bu - 0.9f, r.v + r.d * 0.3f, 0.7f, 1.8f);
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 2; ++b)
          addFurn(F::Table, id, r.u + 2.2f + static_cast<float>(a) * (r.w - 4.6f) / 2.4f, r.v + 1.0f + static_cast<float>(b) * 2.3f, 1.4f, 0.9f);
        break;
      case R::Nave:
        addFurn(F::Altar, id, r.u + r.w * 0.5f - 1.0f, bv - 1.6f, 2.0f, 0.9f);
        for (int b = 0; b < static_cast<int>((r.d - 4.0f) / 1.5f); ++b) for (int a = 0; a < 2; ++a)
          addFurn(F::Pew, id, r.u + 0.8f + static_cast<float>(a) * (r.w * 0.5f), r.v + 2.0f + static_cast<float>(b) * 1.5f, r.w * 0.5f - 1.6f, 0.5f);
        break;
      case R::Classroom:
        addFurn(F::Desk, id, r.u + r.w * 0.5f - 0.8f, bv - 1.2f, 1.6f, 0.7f);
        for (int b = 0; b < 3; ++b) for (int a = 0; a < 3; ++a)
          addFurn(F::Table, id, r.u + 0.8f + static_cast<float>(a) * (r.w - 1.6f) / 3.0f, r.v + 1.4f + static_cast<float>(b) * 1.5f, 1.5f, 0.6f);
        break;
      case R::CouncilHall: addFurn(F::Table, id, r.u + r.w * 0.25f, r.v + r.d * 0.4f, r.w * 0.5f, 1.4f); addFurn(F::Hearth, id, bu - 0.9f, r.v + r.d * 0.3f, 0.7f, 1.8f); break;
      case R::GuardRoom: addFurn(F::Table, id, r.u + r.w * 0.4f, r.v + r.d * 0.35f, 1.8f, 1.0f); addFurn(F::Shelf, id, bu - 0.6f, r.v + 0.4f, 0.45f, 1.8f); break;
      case R::Cell: addFurn(F::Bed, id, r.u, bv - 2.1f, 0.9f, 2.0f); break;
      case R::Office: case R::Vestry: addFurn(F::Desk, id, r.u + r.w * 0.3f, bv - 1.3f, 1.5f, 0.7f); addFurn(F::Shelf, id, bu - 1.4f, r.v + 0.2f, 1.1f, 0.4f); break;
      case R::Storeroom: case R::Cellar:
        for (int a = 0; a < 3; ++a) addFurn(F::Barrel, id, r.u + 0.2f + static_cast<float>(a) * 0.75f, bv - 0.8f, 0.6f, 0.6f);
        addFurn(F::Chest, id, bu - 1.1f, bv - 0.7f, 0.9f, 0.5f); break;
      case R::Workshop: {
        F main = F::Workbench;
        if (i < use.size() && use[i] == Chamber::Forge) { main = F::Anvil; addFurn(F::Hearth, id, bu - 0.9f, r.v + 0.3f, 0.7f, 1.2f); }
        if (i < use.size() && use[i] == Chamber::Loom) main = F::Loom;
        if (pl.kind == PlaceKind::Smithy) main = F::Anvil;
        if (pl.kind == PlaceKind::Weaver) main = F::Loom;
        if (pl.kind == PlaceKind::Mill) main = F::Millstone;
        if (pl.kind == PlaceKind::Bakery) main = F::Oven;
        addFurn(main, id, r.u + r.w * 0.2f, bv - 1.7f, 1.3f, 1.2f); addFurn(main, id, bu - r.w * 0.2f - 1.3f, bv - 1.7f, 1.3f, 1.2f);
        addFurn(F::Workbench, id, r.u + r.w * 0.3f, r.v + 0.9f, 1.6f, 0.7f); break; }
      default: break;
    }
  }
  // Nothing stands in a doorway, and there is room to step in from the street. Whatever would is moved along its wall, or left out.
  auto blocked = [&](const Furn& f, size_t self) {
    const int8_t fl = pl.rooms[static_cast<size_t>(f.room)].floor; 
    for (const Door& d : pl.doors) if (const float deep = d.a < 0 || d.b < 0 ? 1.65f : 0.9f, a = ns ? 0.4f : deep, b = ns ? deep : 0.4f; d.floor == fl && f.x < d.x + a && f.x + f.w > d.x - a && f.y < d.y + b && f.y + f.h > d.y - b) return true;
    for (size_t o = 0; o < pl.furniture.size(); ++o) { const Furn& q = pl.furniture[o]; if (o != self && q.room == f.room && f.x < q.x + q.w && f.x + f.w > q.x && f.y < q.y + q.h && f.y + f.h > q.y) return true; }
    return false;
  };
  auto inDoor = [&](const Furn& f) { const size_t none = static_cast<size_t>(-1); std::vector<Furn> keep; keep.swap(pl.furniture); const bool hit = blocked(f, none); keep.swap(pl.furniture); return hit; };
  for (size_t i = 0; i < pl.furniture.size();) {
    if (!inDoor(pl.furniture[i])) { ++i; continue; }
    const Furn was = pl.furniture[i]; const Room& r = pl.rooms[static_cast<size_t>(was.room)]; bool fits = false;
    for (int k = 2; k < 80 && !fits; ++k) for (int across = 0; across < 2 && !fits; ++across) {
      Furn f = was; const float step = static_cast<float>(k / 2) * (k % 2 ? 0.15f : -0.15f); ((across == 0) == ns ? f.x : f.y) += step;
      if (f.x < r.x + 0.1f || f.y < r.y + 0.1f || f.x + f.w > r.x + r.w - 0.1f || f.y + f.h > r.y + r.h - 0.1f || blocked(f, i)) continue;
      pl.furniture[i] = f; fits = true;
    }
    if (fits) ++i; else pl.furniture.erase(pl.furniture.begin() + static_cast<std::ptrdiff_t>(i));
  }
}

void Town::buildMap(int population) {
  Rng rng(seed_ ^ 0x4c41594fULL);
  const bool village = kind_ == SiteKind::Village, city = kind_ == SiteKind::City, shore = living_ == Living::Fishing && !city;
  const int S = village ? 116 : city ? 268 : population > 420 ? 184 : 166;
  map_.w = S; map_.h = S;
  map_.tiles.assign(static_cast<size_t>(S * S), Tile::Grass);
  const int cx = S * 46 / 100, cy = S / 2;

  // River down the eastern side.
  float phase = rng.range(0, 6.0f), rx = static_cast<float>(S) * (shore ? 0.93f : city ? 0.88f : village ? 0.87f : 0.80f);
  for (int y = 0; y < S; ++y) {
    // A cheap smooth meander built from parabolas, identical on every platform.
    float k = (static_cast<float>(y) / 38.0f + phase); k -= std::floor(k);
    float a = k < 0.5f ? 16 * k * (0.5f - k) : -16 * (k - 0.5f) * (1 - k);
    int x = static_cast<int>(rx + a * 4.0f);
    for (int i = shore ? -9 : -3; i <= (shore ? 30 : 3); ++i) map_.set(x + i, y, Tile::Water);  // a shore, or a river
  }
  // Woods: thick in the north-west and past the river, scattered elsewhere.
  std::vector<float> blob;
  const int woods = city ? 70 : living_ == Living::Logging ? 74 : living_ == Living::Farming ? 34 : 46;
  for (int i = 0; i < woods; ++i) {
    float bx = i < 20 ? rng.range(0, static_cast<float>(S) * 0.34f) : rng.range(0, static_cast<float>(S));
    float by = i < 20 ? rng.range(0, static_cast<float>(S) * 0.24f) : rng.range(0, static_cast<float>(S));
    float dx = bx - static_cast<float>(cx), dy = by - static_cast<float>(cy);
    if (i >= 20 && dx * dx + dy * dy < (city ? 13000.0f : village ? 1100.0f : 3000.0f)) continue;
    blob.push_back(bx); blob.push_back(by); blob.push_back(rng.range(4, 9));
  }
  for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
    if (map_.at(x, y) != Tile::Grass) continue;
    float density = 0.012f;
    for (size_t i = 0; i < blob.size(); i += 3) {
      float dx = static_cast<float>(x) - blob[i], dy = static_cast<float>(y) - blob[i + 1];
      if (dx * dx + dy * dy < blob[i + 2] * blob[i + 2]) density += 0.2f;
    }
    if (rng.chance(std::min(density, 0.62f))) map_.set(x, y, Tile::Tree);
  }
  // Streets: a high street through the square and over the bridge, crossed by lanes.
  const int n1 = cy - S / 5, s1 = cy + S / 5, w1 = cx - S / 4, e1 = cx + S / 5;
  street(map_, rng, 0, cy + 2, cx, cy, 3); street(map_, rng, cx, cy, shore ? static_cast<int>(rx) - 4 : S - 1, cy - 3, 3);  // on a shore it ends as a pier
  street(map_, rng, cx, 6, cx, cy, 2); street(map_, rng, cx, cy, cx, S - 7, 2);
  if (city) {
    for (int k = -3; k <= 3; ++k) { if (k) street(map_, rng, cx + k * 25, cy - 72, cx + k * 25, cy + 72, 2); }
    for (int k = -3; k <= 3; ++k) { if (k) street(map_, rng, cx - 82, cy + k * 22, cx + 82, cy + k * 22, 2); }
  }
  if (!city) {
  street(map_, rng, w1, n1, e1, n1, 2); street(map_, rng, w1, s1, e1, s1, 2);
  street(map_, rng, w1, n1, w1, s1, 2); street(map_, rng, e1, n1, e1, s1, 2);
  }
  if (kind_ == SiteKind::Town) {
  street(map_, rng, w1 - 14, cy - S / 9, cx, cy - S / 9, 2); street(map_, rng, cx, cy + S / 10, e1, cy + S / 10, 2);
  street(map_, rng, cx, S * 5 / 6, e1 - 4, S * 5 / 6, 2); street(map_, rng, w1 + 6, S / 6, cx, S / 6, 2);
  }
  const int sqW = village ? 6 : city ? 12 : 8, sqH = village ? 5 : city ? 9 : 6;  // half the size of the square
  for (int y = cy - sqH; y < cy + sqH; ++y) for (int x = cx - sqW; x < cx + sqW; ++x) map_.set(x, y, Tile::Paving);
  if (city) for (int k = 0; k < 2; ++k) {  // the walls, open where the roads go through
    auto wall = [&](int x, int y) { Tile t = map_.at(x, y); if (t == Tile::Grass || t == Tile::Tree) map_.set(x, y, Tile::Wall); };
    for (int x = cx - 91; x <= cx + 91; ++x) { wall(x, cy - 81 - k); wall(x, cy + 81 + k); }
    for (int y = cy - 82; y <= cy + 82; ++y) { wall(cx - 90 - k, y); wall(cx + 90 + k, y); }
  }

  auto field = [&](PlaceKind k, Tile t, int x, int y, int w, int h, const char* nm) {
    int bestX = x, bestY = y; float best = 1e9f;
    for (int tryNo = 0; tryNo < 500; ++tryNo) {  // slide to somewhere free of streets and water
      int px = x + rng.between(-14, 14), py = y + rng.between(-14, 14);
      if (px < 1 || py < 1 || px + w >= S - 1 || py + h >= S - 1) continue;
      bool ok = true;
      for (int j = -1; j <= h && ok; ++j) for (int i = -1; i <= w && ok; ++i) { Tile q = map_.at(px + i, py + j); ok = q == Tile::Grass || q == Tile::Tree; }
      if (!ok) continue;
      float d = static_cast<float>((px - x) * (px - x) + (py - y) * (py - y));
      if (d < best) { best = d; bestX = px; bestY = py; }
    }
    if (best > 1e8f) return static_cast<Id>(None);
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) map_.set(bestX + i, bestY + j, t);
    Id id = addPlace(k, bestX, bestY, w, h, 0, rng); L(id).name = nm; return id;
  };

  static const char* const graves[] = {"Stillgarden", "Restfield", "the Long Acre", "Quietstone", "Lanternrest", "the Yew Garth", "Softearth", "Starfall Yard"};
  static const char* const woodsNames[] = {"Thornwood", "Hartwood", "the Tanglewood", "Birchhallow", "Owlwood", "the Greenholt", "Foxcover", "the Old Holt"};
  const size_t nameAt = static_cast<size_t>(inRegion_ ? index_ % 8 : 0);
  Id sq = addPlace(PlaceKind::Square, cx - sqW, cy - sqH, sqW * 2, sqH * 2, 0, rng); L(sq).name = village ? "the green" : "Market Square";
  field(PlaceKind::Graveyard, Tile::Grave, cx + (village ? 12 : 14), cy - (village ? 20 : 24), village ? 8 : 12, village ? 7 : 9, graves[nameAt]);
  if (city) {
    field(PlaceKind::Field, Tile::Crop, cx - 60, 12, 26, 15, "North Field"); field(PlaceKind::Field, Tile::Crop, cx + 12, 14, 26, 15, "Upper Field");
    field(PlaceKind::Field, Tile::Crop, cx - 50, S - 34, 26, 15, "South Field"); field(PlaceKind::Meadow, Tile::Pasture, cx + 22, S - 34, 26, 17, "Far Meadow");
  } else if (village) {
    const bool farms = living_ == Living::Farming, herds = living_ == Living::Herding;
    field(PlaceKind::Field, Tile::Crop, 5, cy + 10, 22, 14, "West Field");
    if (farms) { field(PlaceKind::Field, Tile::Crop, 10, S - 20, 24, 14, "South Field"); field(PlaceKind::Field, Tile::Crop, cx + 8, S - 20, 24, 14, "Low Acre"); field(PlaceKind::Field, Tile::Crop, cx + 8, 6, 22, 12, "High Acre"); }
    if (farms || herds) field(PlaceKind::Meadow, Tile::Pasture, 5, cy - 18, 16, 13, "Upper Meadow");
    if (herds) { field(PlaceKind::Meadow, Tile::Pasture, 10, S - 22, 26, 16, "Far Meadow"); field(PlaceKind::Meadow, Tile::Pasture, cx + 8, S - 22, 24, 16, "Low Meadow"); }
  } else {
  field(PlaceKind::Field, Tile::Crop, 5, cy + 12, 22, 15, "West Field");
  field(PlaceKind::Field, Tile::Crop, 12, S - 24, 24, 15, "South Field");
  field(PlaceKind::Field, Tile::Crop, cx + 14, S - 20, 22, 13, "Low Acre");
  field(PlaceKind::Field, Tile::Crop, 4, cy - 14, 18, 11, "Hollow Field");
  field(PlaceKind::Meadow, Tile::Pasture, S - 22, cy + 16, 17, 22, "Far Meadow");
  field(PlaceKind::Meadow, Tile::Pasture, S - 22, cy - 32, 17, 18, "Upper Meadow");
  }
  Id gate = addPlace(PlaceKind::Gate, 1, cy, 4, 4, 0, rng); L(gate).name = "West Gate";
  for (int side = 0; side < 2; ++side) {
    int y = side ? cy + 22 : cy - 18, x = static_cast<int>(rx) - 8;
    while (map_.at(x, y) != Tile::Water && x < S) ++x;
    for (int j = 0; j < 9; ++j) for (int i = -4; i < 0; ++i) if (map_.at(x + i, y + j) == Tile::Tree) map_.set(x + i, y + j, Tile::Grass);
    Id b = addPlace(PlaceKind::Riverbank, x - 3, y, 3, 9, 0, rng); L(b).name = side ? "the lower landing" : "the willow bank";
  }
  Id wd = addPlace(PlaceKind::Woods, 16, 10, 16, 14, 0, rng); L(wd).name = woodsNames[nameAt];
  for (int j = 0; j < 4; ++j) for (int i = 0; i < 5; ++i) if (map_.at(22 + i, 15 + j) == Tile::Tree) map_.set(22 + i, 15 + j, Tile::Grass);

  // Buildings, most important first, each on the best free frontage near where it wants to be.
  std::vector<Spec> want;
  using K = PlaceKind;
  const int rxi = static_cast<int>(rx);
  using V = Living;
  if (village) {
    want = {{K::Temple, 6, 9, cx + 9, cy - 7, 2}, {K::Tavern, 7, 6, cx - 9, cy + 5, 2}, {K::Store, 6, 5, cx + 7, cy + 7, 2}, {K::Bakery, 5, 5, cx - 9, cy - 6, 3},
      {K::Mill, 6, 6, shore ? cx + 14 : rxi - 8, cy + 3, 5}, {K::Smithy, 5, 5, cx + 14, cy + 4, 4}, {K::Builder, 6, 5, cx - 16, cy - 8, 6}, {K::Farm, 7, 6, 14, cy + 4, 8}};
    if (living_ == V::Farming) { want.push_back({K::Farm, 7, 6, 18, S - 26, 8}); want.push_back({K::Farm, 7, 6, cx + 8, S - 26, 8}); want.push_back({K::Pasture, 7, 6, 14, cy - 8, 8}); }
    if (living_ == V::Fishing) for (int k = 0; k < 3; ++k) want.push_back({K::Fishery, 5, 5, static_cast<int>(rx) - 14, cy - 14 + k * 14, 4});
    if (living_ == V::Mining) { want.push_back({K::Mine, 6, 6, S - 6, cy - 4, 8}); want.push_back({K::Mine, 6, 6, cx + 6, 10, 8}); }
    if (living_ == V::Logging) { want.push_back({K::Woodcutter, 6, 5, 28, 26, 6}); want.push_back({K::Woodcutter, 6, 5, cx, 12, 6}); want.push_back({K::Carpenter, 6, 6, cx - 14, cy + 14, 6}); }
    if (living_ == V::Herding) { want.push_back({K::Pasture, 7, 6, 14, cy - 8, 8}); want.push_back({K::Pasture, 7, 6, 18, S - 26, 8}); want.push_back({K::Pasture, 7, 6, cx + 8, S - 26, 8}); want.push_back({K::Weaver, 6, 5, cx + 12, cy + 12, 6}); }
  } else if (city) {
    struct Q { K k; int w, d, n; float reach; }; const Q list[] = {{K::Hall, 9, 8, 1, 8}, {K::Temple, 9, 13, 3, 55}, {K::Watch, 7, 6, 2, 50}, {K::Tavern, 8, 7, 5, 66}, {K::Store, 6, 5, 3, 50}, {K::Bakery, 5, 5, 4, 60}, {K::Butcher, 5, 5, 3, 55},
      {K::Apothecary, 6, 5, 2, 50}, {K::School, 7, 6, 2, 50}, {K::Smithy, 6, 5, 3, 66}, {K::Tailor, 5, 4, 3, 50}, {K::Weaver, 6, 5, 2, 60}, {K::Carpenter, 6, 6, 3, 66}, {K::Builder, 6, 6, 3, 74}};
    for (const Q& e : list) for (int k = 0; k < e.n; ++k) {  // spread each trade through the districts
      const float spin = (static_cast<float>(k) + rng.unit() * 0.5f) / static_cast<float>(e.n) * 4; const int side = static_cast<int>(spin); const float f = spin - static_cast<float>(side);
      const float r = e.n == 1 ? 0.2f : k == 0 ? 0.3f : 1.0f, px = side == 0 ? 1 - 2 * f : side == 1 ? -1.0f : side == 2 ? 2 * f - 1 : 1.0f, py = side == 0 ? 1.0f : side == 1 ? 1 - 2 * f : side == 2 ? -1.0f : 2 * f - 1;
      want.push_back({e.k, e.w, e.d, cx + static_cast<int>(px * e.reach * r), cy + static_cast<int>(py * e.reach * r), 8});
    }
    for (int k = 0; k < 2; ++k) want.push_back({K::Mill, 6, 6, rxi - 10, cy - 8 + k * 14, 6});
    for (int k = 0; k < 5; ++k) want.push_back({K::Fishery, 5, 5, rxi - 12, cy - 30 + k * 20, 6});
    want.push_back({K::Farm, 7, 6, cx - 30, 30, 10}); want.push_back({K::Farm, 7, 6, cx + 10, 30, 10}); want.push_back({K::Farm, 7, 6, cx - 20, S - 38, 10}); want.push_back({K::Pasture, 7, 6, cx + 14, S - 38, 10}); want.push_back({K::Woodcutter, 6, 5, 36, 30, 10});
  } else {
  want.push_back({K::Temple, 8, 12, cx + 12, cy - 10, 2}); want.push_back({K::Hall, 8, 7, cx, cy - 10, 1});
  want.push_back({K::Watch, 6, 6, cx - 12, cy, 2}); want.push_back({K::Tavern, 8, 7, cx + 10, cy + 6, 1});
  want.push_back({K::Store, 6, 5, cx - 6, cy + 9, 2}); want.push_back({K::Bakery, 5, 5, cx + 4, cy + 10, 2});
  want.push_back({K::Butcher, 5, 5, cx - 10, cy + 8, 3}); want.push_back({K::Apothecary, 6, 5, cx - 8, cy - 10, 3});
  want.push_back({K::School, 6, 6, cx - 16, cy - 14, 5}); want.push_back({K::Mill, 6, 6, rxi - 8, cy - 2, 4});
  want.push_back({K::Smithy, 6, 5, cx + 20, cy + 4, 4}); want.push_back({K::Smithy, 5, 5, cx - 26, cy + 4, 6});
  want.push_back({K::Tavern, 7, 6, w1, cy + 6, 6}); want.push_back({K::Bakery, 5, 5, cx - 22, cy - 16, 6});
  want.push_back({K::Tailor, 5, 4, cx + 6, cy + 14, 5}); want.push_back({K::Weaver, 6, 5, cx + 14, cy + 16, 6});
  want.push_back({K::Carpenter, 6, 6, cx - 14, cy + 18, 6}); want.push_back({K::Builder, 6, 6, cx + 22, cy - 14, 8});
  want.push_back({K::Fishery, 5, 5, rxi - 8, cy + 20, 6}); want.push_back({K::Fishery, 5, 5, rxi - 8, cy - 18, 6});
  want.push_back({K::Woodcutter, 6, 5, 28, S / 6, 6}); want.push_back({K::Mine, 6, 6, S - 6, cy - 4, 8});
  want.push_back({K::Farm, 7, 6, 14, cy + 4, 8}); want.push_back({K::Farm, 7, 6, w1, s1 + 4, 8});
  want.push_back({K::Farm, 7, 6, cx + 8, S * 5 / 6, 8}); want.push_back({K::Farm, 6, 6, 12, cy - 4, 8});
  want.push_back({K::Pasture, 7, 6, S - 14, cy + 6, 8}); want.push_back({K::Pasture, 7, 6, S - 14, cy - 10, 8});
  }
  if (kind_ == SiteKind::Town && living_ != V::Market) {  // a town known for one thing does without others
    auto drop = [&](K k, int n) { for (size_t i = want.size(); i-- > 0 && n > 0;) if (want[i].kind == k) { want.erase(want.begin() + static_cast<std::ptrdiff_t>(i)); --n; } };
    auto more = [&](K k, int w, int d, int x, int y) { want.push_back({k, w, d, x, y, 7}); };
    if (living_ != V::Mining) drop(K::Mine, 1);
    if (living_ == V::Farming) { drop(K::Smithy, 1); drop(K::Fishery, 1); more(K::Farm, 7, 6, cx - 10, S * 5 / 6); more(K::Mill, 6, 6, rxi - 8, cy + 8); more(K::Bakery, 5, 5, cx + 14, cy - 18); }
    if (living_ == V::Fishing) { drop(K::Pasture, 2); drop(K::Farm, 1); more(K::Fishery, 5, 5, rxi - 12, cy + 4); more(K::Fishery, 5, 5, rxi - 12, cy + 34); more(K::Tavern, 7, 6, rxi - 14, cy - 8); }
    if (living_ == V::Mining) { drop(K::Farm, 2); drop(K::Fishery, 1); drop(K::Pasture, 1); more(K::Mine, 6, 6, S - 6, cy + 10); more(K::Smithy, 6, 5, cx + 20, cy + 14); more(K::Smithy, 6, 5, cx - 26, cy + 14); }
    if (living_ == V::Logging) { drop(K::Farm, 2); drop(K::Pasture, 1); more(K::Woodcutter, 6, 5, cx, S / 6); more(K::Carpenter, 6, 6, cx - 20, cy - 24); more(K::Builder, 6, 6, cx + 10, cy - 30); }
    if (living_ == V::Herding) { drop(K::Farm, 2); drop(K::Fishery, 1); more(K::Pasture, 7, 6, 14, cy + 12); more(K::Weaver, 6, 5, cx + 20, cy + 20); more(K::Tailor, 5, 4, cx - 6, cy + 16); }
  }
  const int houses = population * 41 / 100 + (village ? 8 : 14);  // homes for everyone, some empty, some plots still unbuilt
  for (int i = 0; i < houses; ++i) {
    bool big = i % 5 < 2;
    want.push_back({K::House, big ? 5 : (i % 5 == 2 ? 4 : 4), big ? 4 : (i % 5 == 4 ? 3 : 4), cx, cy, static_cast<float>(S) * (village ? 0.22f : city ? 0.30f : 0.5f)});
  }
  std::vector<std::pair<int, int>> roads;
  for (int y = 2; y < S - 2; ++y) for (int x = 2; x < S - 2; ++x) { Tile t = map_.at(x, y); if (t == Tile::Road || t == Tile::Paving) roads.push_back({x, y}); }
  int unbuiltFrom = houses * 87 / 100, houseNo = 0;
  for (const Spec& s : want) {
    float best = 1e9f; int bx = 0, by = 0, bw = 0, bh = 0, bf = 0;
    for (int c = 0; c < (city ? 5200 : 2600); ++c) {
      auto [x, y] = roads[static_cast<size_t>(rng.below(static_cast<int>(roads.size())))];
      int f = rng.below(4), w = (f == 0 || f == 2) ? s.w : s.d, h = (f == 0 || f == 2) ? s.d : s.w, tx, ty;
      if (f == 0) { tx = x - w / 2; ty = y - h; } else if (f == 2) { tx = x - w / 2; ty = y + 1; }
      else if (f == 1) { tx = x + 1; ty = y - h / 2; } else { tx = x - w; ty = y - h / 2; }
      float dx = static_cast<float>(tx + w / 2 - s.cx), dy = static_cast<float>(ty + h / 2 - s.cy);
      float score = std::sqrt(dx * dx + dy * dy) + rng.range(0, s.spread);
      if (score >= best) continue;
      bool ok = tx > 1 && ty > 1 && tx + w < S - 2 && ty + h < S - 2;
      for (int j = -1; j <= h && ok; ++j) for (int i = -1; i <= w && ok; ++i) {
        Tile t = map_.at(tx + i, ty + j);
        bool inside = i >= 0 && j >= 0 && i < w && j < h;
        ok = t == Tile::Grass || t == Tile::Tree || (!inside && t != Tile::Building && t != Tile::Water);
      }
      if (ok) { best = score; bx = tx; by = ty; bw = w; bh = h; bf = f; }
    }
    if (best > 1e8f) continue;
    for (int j = -1; j <= bh; ++j) for (int i = -1; i <= bw; ++i) {
      bool inside = i >= 0 && j >= 0 && i < bw && j < bh;
      Tile t = map_.at(bx + i, by + j);
      if (inside) map_.set(bx + i, by + j, Tile::Building);
      else if (t == Tile::Grass || t == Tile::Tree) map_.set(bx + i, by + j, Tile::Yard);
    }
    Id id = addPlace(s.kind, bx, by, bw, bh, bf, rng);
    if (s.kind == K::House) {
      L(id).built = houseNo++ < unbuiltFrom;
      L(id).name = "house";
    }
  }
  // Open places are entered at the walkable tile nearest their middle, on the town side of any water.
  for (Place& pl : places_) {
    if (!pl.outdoor || stepCost(map_.at(pl.doorX, pl.doorY))) continue;
    int best = 1 << 20, bx = pl.doorX, by = pl.doorY;
    for (int y = pl.ty - 6; y < pl.ty + pl.th + 6; ++y) for (int x = pl.tx - 8; x < pl.tx + pl.tw; ++x) {
      int d = (x - pl.doorX) * (x - pl.doorX) + (y - pl.doorY) * (y - pl.doorY);
      if (stepCost(map_.at(x, y)) && d < best) { best = d; bx = x; by = y; }
    }
    pl.tx += bx - pl.doorX; pl.doorX = bx; pl.doorY = by;
  }
  buildRoutes();
}

// The way to one place from everywhere, spreading outward from its door.
void Town::routeFor(size_t place, const std::vector<uint8_t>& cost) {
  const int w = map_.w; const size_t n = cost.size();  // the outermost tiles are blocked, so no edge checks are needed
  std::vector<uint8_t>& dir = flow_[place];
  dir.assign(n, 255);
  static constexpr int kWay = 64;
  std::vector<uint16_t> dist(n, 65535);
  std::vector<int> ring[kWay];
  const Place& pl = places_[place];
  const int start = pl.doorY * w + pl.doorX; int open = 1;
  int step[8]; uint8_t back[8]; for (int k = 0; k < 8; ++k) { step[k] = kDy[k] * w + kDx[k]; back[k] = static_cast<uint8_t>(k < 4 ? (k + 2) % 4 : 4 + (k - 4 + 2) % 4); }
  dist[static_cast<size_t>(start)] = 0; dir[static_cast<size_t>(start)] = 8; ring[0].push_back(start);
  for (int d = 0; open > 0; ++d) {
    std::vector<int>& bucket = ring[d % kWay];
    for (size_t i = 0; i < bucket.size(); ++i) {
      const int c = bucket[i]; --open;
      if (dist[static_cast<size_t>(c)] != d) continue;
      for (int k = 0; k < 8; ++k) {
        const size_t ni = static_cast<size_t>(c + step[k]);
        int t = cost[ni]; if (!t) continue;
        if (k >= 4) { if (!cost[static_cast<size_t>(c + kDx[k])] || !cost[static_cast<size_t>(c + kDy[k] * w)]) continue; t = t * 7 / 5; }
        const int nd = d + t;
        if (nd < dist[ni]) { dist[ni] = static_cast<uint16_t>(nd); dir[ni] = back[k]; ring[nd % kWay].push_back(static_cast<int>(ni)); ++open; }
      }
    }
    bucket.clear();
  }
  // Follow the arrows from every other door, remembering lengths already worked out.
  std::vector<float> metres(n, -1); metres[static_cast<size_t>(start)] = 0; std::vector<int> path;
  for (size_t from = 0; from < places_.size(); ++from) {
    if (from == place) continue;
    int c = places_[from].doorY * w + places_[from].doorX; path.clear();
    while (metres[static_cast<size_t>(c)] < 0 && dir[static_cast<size_t>(c)] < 8) { path.push_back(c); c += step[dir[static_cast<size_t>(c)]]; }
    float m = std::max(0.0f, metres[static_cast<size_t>(c)]);
    for (size_t i = path.size(); i-- > 0;) { m += dir[static_cast<size_t>(path[i])] < 4 ? 2.0f : 2.83f; metres[static_cast<size_t>(path[i])] = m; }
    travel_[from * places_.size() + place] = static_cast<uint16_t>(clampi(static_cast<int>(m / 75.0f + 0.5f), 1, 60));
    if (!slow_.empty()) slow_[from * places_.size() + place] = static_cast<uint16_t>(clampi(static_cast<int>(m / pace_ + 0.5f), 1, 240));
  }
}

std::vector<Vec2> Town::route(Id from, Id to) const {
  std::vector<Vec2> out;
  if (from < 0 || to < 0) return out;
  const Place& a = L(from);
  const std::vector<uint8_t>& dir = flow_[static_cast<size_t>(to)];
  int x = a.doorX, y = a.doorY;
  for (int i = 0; i < 2000; ++i) {
    out.push_back({(static_cast<float>(x) + 0.5f) * kTile, (static_cast<float>(y) + 0.5f) * kTile});
    uint8_t d = dir[static_cast<size_t>(y * map_.w + x)];
    if (d >= 8) break;
    x += kDx[d]; y += kDy[d];
  }
  return out;
}

void Town::buildRoutes() {
  const size_t n = places_.size();
  byKind_.assign(static_cast<size_t>(kPlaceKinds), {});
  for (const Place& pl : places_) byKind_[static_cast<size_t>(pl.kind)].push_back(pl.id);
  flow_.assign(n, {}); travel_.assign(n * n, 0); slow_.assign(pace_ == 75 ? 0 : n * n, 0);
  std::vector<uint8_t> cost(static_cast<size_t>(map_.w * map_.h), 0);
  for (int y = 1; y < map_.h - 1; ++y) for (int x = 1; x < map_.w - 1; ++x) cost[static_cast<size_t>(y * map_.w + x)] = static_cast<uint8_t>(stepCost(map_.at(x, y)));
  for (size_t i = 0; i < n; ++i) routeFor(i, cost);
}

int Town::travelMinutes(Id a, Id b) const {
  if (slow_.empty() || a < 0 || b < 0 || a == b) return reach(a, b);
  return slow_[static_cast<size_t>(a) * places_.size() + static_cast<size_t>(b)];
}

void Town::setWalkMetresPerMinute(float metres) {
  const float to = metres >= 4 ? std::min(metres, 200.0f) : 4.0f;
  if (to != pace_) { pace_ = to; buildRoutes(); }
}

int Town::reach(Id a, Id b) const {
  if (a < 0 || b < 0 || a == b) return 0;
  return travel_[static_cast<size_t>(a) * places_.size() + static_cast<size_t>(b)];
}

// Where someone stands, sits or lies inside the place they are at.
Vec2 Town::spotIn(const Person& p, int8_t& floor) const {
  floor = 0;
  if (p.act.place < 0) return {};
  const Place& pl = L(p.act.place);
  uint64_t h = mix64(static_cast<uint64_t>(p.id) * 7919u + static_cast<uint64_t>(p.arriveT));
  auto u = [&]() { h = mix64(h); return static_cast<float>(h >> 40) / 16777216.0f; };
  if (pl.outdoor) {
    float w = static_cast<float>(pl.tw) * kTile, d = static_cast<float>(pl.th) * kTile;
    return {static_cast<float>(pl.tx) * kTile + w * (0.08f + 0.84f * u()), static_cast<float>(pl.ty) * kTile + d * (0.08f + 0.84f * u())};
  }
  if (p.act.kind == Act::FightFire || p.act.kind == Act::Build) {  // a ring of people around the building, thickest at the front
    float w = static_cast<float>(pl.tw) * kTile, d = static_cast<float>(pl.th) * kTile, x0 = static_cast<float>(pl.tx) * kTile, y0 = static_cast<float>(pl.ty) * kTile;
    int side = u() < 0.45f ? pl.facing : static_cast<int>(u() * 3.999f); float k = u(), out = 0.7f + u() * 2.6f;
    if (side == 0) return {x0 + w * k, y0 + d + out};
    if (side == 1) return {x0 - out, y0 + d * k};
    if (side == 2) return {x0 + w * k, y0 - out};
    return {x0 + w + out, y0 + d * k};
  }
  using R = RoomKind; using F = FurnKind;
  // Preferred furniture for the activity.
  bool wantBed = p.act.kind == Act::Sleep || p.act.kind == Act::RestSick;
  auto isBed = [](F k) { return k == F::Bed || k == F::DoubleBed; };
  if (wantBed || p.act.kind == Act::Jail) {
    std::vector<const Furn*> beds; std::vector<int> cap;
    for (const Furn& f : pl.furniture) {
      if (!isBed(f.kind)) continue;
      bool cell = pl.rooms[static_cast<size_t>(f.room)].kind == R::Cell;
      if (cell != (p.act.kind == Act::Jail)) continue;
      beds.push_back(&f); if (f.kind == F::DoubleBed) beds.push_back(&f);
    }
    if (!beds.empty()) {
      size_t slot = static_cast<size_t>(p.id);
      if (p.household >= 0 && houseOf(p).home == pl.id) {
        // Couples share a double bed; everyone keeps the same place every night.
        const std::vector<Id>& m = houseOf(p).members; std::vector<Id> order;
        for (Id q : m) if (P(q).bond == Bond::Married && P(q).partner > q) { order.push_back(q); order.push_back(P(q).partner); }
        for (Id q : m) if (std::find(order.begin(), order.end(), q) == order.end()) order.push_back(q);
        slot = static_cast<size_t>(std::find(order.begin(), order.end(), p.id) - order.begin());
      }
      const Furn& f = *beds[slot % beds.size()];
      floor = pl.rooms[static_cast<size_t>(f.room)].floor;
      float k = f.kind == F::DoubleBed ? (slot % 2 ? 0.75f : 0.25f) : 0.5f;
      return f.w < f.h ? Vec2{f.x + f.w * k, f.y + f.h * 0.4f} : Vec2{f.x + f.w * 0.4f, f.y + f.h * k};
    }
  }
  std::vector<int> rooms;
  bool staff = p.business >= 0 && B(p.business).place == pl.id && p.act.kind == Act::Work;
  auto pick = [&](std::initializer_list<R> ks) { for (R k : ks) for (size_t i = 0; i < pl.rooms.size(); ++i) if (pl.rooms[i].kind == k) rooms.push_back(static_cast<int>(i)); };
  if (staff) {
    switch (pl.kind) {
      case PlaceKind::Tavern: pick({R::Taproom, R::Kitchen}); break;
      case PlaceKind::Temple: pick({R::Nave, R::Vestry}); break;
      case PlaceKind::Hall: pick({R::Office, R::CouncilHall}); break;
      case PlaceKind::School: pick({R::Classroom}); break;
      case PlaceKind::Watch: pick({R::GuardRoom, R::Office}); break;
      case PlaceKind::Apothecary: pick({R::Workshop, R::ShopFloor}); break;
      case PlaceKind::Store: pick({R::ShopFloor}); break;
      default: pick({R::Workshop, R::Workshop, R::ShopFloor}); break;
    }
  } else {
    switch (p.act.kind) {
      case Act::Chores: pick({R::Kitchen, R::Storeroom, R::MainRoom}); break;
      case Act::Steal: pick({R::Storeroom, R::Office}); break;
      case Act::Hobby: pick({R::MainRoom, R::Bedroom}); break;
      case Act::SeeHealer: pick({R::Sickroom, R::ShopFloor}); break;
      default: pick({R::MainRoom, R::Taproom, R::Nave, R::Classroom, R::ShopFloor, R::GuardRoom, R::CouncilHall}); break;
    }
  }
  if (rooms.empty()) rooms.push_back(0);
  const size_t ri = static_cast<size_t>(rooms[static_cast<size_t>(u() * 0.999f * static_cast<float>(rooms.size()))]);
  const Room& r = pl.rooms[ri]; floor = r.floor;
  // Stand next to a piece of furniture when there is one.
  std::vector<const Furn*> fs;
  for (const Furn& f : pl.furniture) if (static_cast<size_t>(f.room) == ri && f.kind != F::Shelf && f.kind != F::Barrel) fs.push_back(&f);
  if (!fs.empty() && u() < 0.85f) {
    const Furn& f = *fs[static_cast<size_t>(u() * 0.999f * static_cast<float>(fs.size()))];
    int side = static_cast<int>(u() * 3.999f); float k = u();
    Vec2 s{};
    if (side == 0) s = {f.x + f.w * k, f.y - 0.4f}; else if (side == 1) s = {f.x + f.w * k, f.y + f.h + 0.4f};
    else if (side == 2) s = {f.x - 0.4f, f.y + f.h * k}; else s = {f.x + f.w + 0.4f, f.y + f.h * k};
    return {clampf(s.x, r.x + 0.35f, r.x + r.w - 0.35f), clampf(s.y, r.y + 0.35f, r.y + r.h - 0.35f)};
  }
  return {r.x + 0.4f + (r.w - 0.8f) * u(), r.y + 0.4f + (r.h - 0.8f) * u()};
}

PersonView Town::view(Id person, double t) const {
  const Person& p = P(person);
  PersonView v{};
  if (p.act.place < 0) return v;
  if (t < static_cast<double>(p.arriveT) && p.from >= 0 && p.arriveT > p.departT) {
    std::vector<Vec2> r = route(p.from, p.act.place);
    double k = (t - static_cast<double>(p.departT)) / static_cast<double>(p.arriveT - p.departT);
    float s = clampf(static_cast<float>(k), 0, 1) * static_cast<float>(r.size() - 1);
    size_t i = static_cast<size_t>(s); if (i + 1 >= r.size()) i = r.size() >= 2 ? r.size() - 2 : 0;
    float f = s - static_cast<float>(i); Vec2 a = r[i], b = r.size() > 1 ? r[i + 1] : r[i];
    float lane = (static_cast<float>(p.id % 5) - 2.0f) * 0.35f;  // so people do not walk in single file
    v.pos = {a.x + (b.x - a.x) * f + lane, a.y + (b.y - a.y) * f - lane}; v.walking = true;
    return v;
  }
  v.pos = spotIn(p, v.floor); v.indoors = !L(p.act.place).outdoor && p.act.kind != Act::FightFire && p.act.kind != Act::Build;
  return v;
}

}  // namespace hz
