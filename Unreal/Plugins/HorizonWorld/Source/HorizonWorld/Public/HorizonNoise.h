#pragma once

#include <cstdint>
#include <vector>

/** Every sound in the game, worked out from nothing: no recordings. Plain C++. */
namespace hz::noise
{
constexpr int Rate = 24000;  // samples in a second, one channel

/** Sounds that go on and on. The end of each runs into its beginning. */
enum class Bed : uint8_t { Wind, Leaves, Rain, River, Fire, Voices, Crickets, Count };
/** Sounds that happen once. Step is a foot on earth or grass. */
enum class Hit : uint8_t { Step, StepStone, StepWood, StepSnow, StepWater, Hoof, Hammer, Anvil, Bird, Owl, Bell, Bark, Meow, Neigh, LightMagic, DarkMagic, Splash, Thunder, Smash, Catch, Hiss, Boom, Horn, Clash, Shout, Growl, Roar, Howl, Yelp, Thud, Count };
constexpr int Beds = static_cast<int>(Bed::Count), Hits = static_cast<int>(Hit::Count), Takes = 4;

/** From -1 to 1. */
std::vector<float> bed(Bed kind);
/** Take is from 0 to 3, so that the same thing does not sound the same twice running. */
std::vector<float> hit(Hit kind, int take);
}  // namespace hz::noise
