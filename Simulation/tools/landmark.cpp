// Lists a region's landmarks: hzlandmark [seed]
#include "horizon/region.h"
#include <cstdio>
#include <cstdlib>
using namespace hz;
int main(int c, char** v) {
  RegionConfig k; k.seed = c > 1 ? strtoull(v[1], nullptr, 10) : 5; Region r(k); printf("%s, %zu landmarks\n", r.name().c_str(), r.landmarks().size());
  for (const Landmark& m : r.landmarks()) printf("%3d (%3d,%3d) reach %d %-22s %-28s %s\n    %s %s\n", m.id, m.x, m.y, m.reach, landmarkKindName(m.kind), m.name.c_str(), m.town >= 0 ? r.town(m.town).name().c_str() : "", r.landmarkText(m.id).c_str(), r.landmarkPast(m.id).c_str());
  for (int t = 0; t < r.size(); ++t) for (Id i = 10; i < 14; ++i) printf("%s: %s\n", r.town(t).name().c_str(), r.town(t).say(i, Topic::Sights).c_str());
}
