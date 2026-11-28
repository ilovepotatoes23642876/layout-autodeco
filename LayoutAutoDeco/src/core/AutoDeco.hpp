#pragma once

// Auto Deco: looks at the blocks in a level and decorates around them using
// a Theme: glow along edges, things on top of blocks, things hanging under
// ceilings, floating decoration and big background shapes. Also produces the
// color channel settings for the theme.

#include "GDObject.hpp"
#include "Theme.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace lad {

// An object read from the editor (level-string coordinates).
struct LevelObject {
    int id = 0;
    int type = 0; // GameObjectType as an int (0 = solid, 2 = hazard, ...)
    double x = 0.0;
    double y = 0.0;
    double scaleX = 1.0;
    double scaleY = 1.0;
    bool isOurDeco = false; // belongs to kDecoGroup (from a previous run)
};

struct ColorSetting {
    int channel = 0;
    RGB color;
    bool blending = false;
    float opacity = 1.f;
};

struct DecoOptions {
    int intensity = 1;   // 0 = light, 1 = medium, 2 = heavy
    bool glow = true;
    bool recolor = true; // also change BG / ground / block colors
    uint64_t seed = 1;
};

struct DecoResult {
    std::vector<GDObject> objects;
    std::vector<ColorSetting> colors;
    int solidCells = 0;
};

DecoResult autoDecorate(std::vector<LevelObject> const& level, Theme const& theme, DecoOptions const& options);

} // namespace lad
