#pragma once

// Layout generator: turns a few answers (mode, difficulty, length, speed)
// into a playable layout made of plain blocks, spikes, orbs and portals.
// Pure C++, no Geode dependencies, so it can be unit tested anywhere.

#include "GDObject.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lad {

enum class GameMode { Cube = 0, Ship, Ball, Ufo, Wave, Robot, Spider, Swing, Mixed };
constexpr int kGameModeCount = 9;

enum class Difficulty { Easy = 0, Normal, Hard, Harder, Insane, Demon };
constexpr int kDifficultyCount = 6;

constexpr int kLengthCount = 5; // Tiny, Short, Medium, Long, XL
constexpr int kSpeedCount = 5;  // 0.5x, 1x, 2x, 3x, 4x

char const* gameModeName(GameMode mode);
char const* difficultyName(Difficulty difficulty);
char const* lengthName(int length);
char const* speedName(int speed);
double lengthSeconds(int length);
double speedUnitsPerSecond(int speed);

struct GenOptions {
    GameMode mode = GameMode::Cube;
    Difficulty difficulty = Difficulty::Normal;
    int length = 2; // index into the length table
    int speed = 1;  // index into the speed table
    uint64_t seed = 1;
    // Generation starts at this x (level-string coordinates). Use the x of the
    // last object in the level to append, or 0 for an empty level.
    double startX = 0.0;
};

struct GenResult {
    std::vector<GDObject> objects;
    double startX = 0.0;
    double endX = 0.0;
    double seconds = 0.0;
    std::vector<GameMode> sections;
};

GenResult generateLayout(GenOptions const& options);

} // namespace lad
