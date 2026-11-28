#pragma once

// Theme engine: turns whatever the player types ("lava", "icy blue cave",
// "pink neon city", "my cool theme") into a color palette and a set of
// decoration objects.

#include "GDObject.hpp"

#include <string>
#include <vector>

namespace lad {

struct Theme {
    std::string name;

    // colors
    RGB bg, ground, ground2, line, middle, middle2;
    RGB outline; // block outlines (also the Obj channel)
    RGB spike;
    RGB glow;
    RGB deco;    // things sitting on blocks
    RGB air;     // floating decoration
    RGB back;    // big background shapes
    float airOpacity = 0.85f;
    float backOpacity = 0.3f;

    // decoration object pools (object IDs)
    std::vector<int> surfaceDeco;     // placed on top of blocks
    std::vector<int> groundDeco;      // placed on the ground line
    std::vector<int> hangingDeco;     // placed under ceilings as-is
    std::vector<int> hangingFlipDeco; // placed under ceilings rotated 180
    std::vector<int> airDeco;         // floating in empty space
    std::vector<int> backDeco;        // big shapes far in the background
    bool rotateAir = false;           // random rotation for floating deco
};

struct ThemeMatch {
    Theme theme;
    // -1 = text asked for less deco, 0 = no hint, 1 = text asked for more
    int intensityHint = 0;
    // true when no preset keyword matched and the palette was made up from
    // the text itself
    bool procedural = false;
};

ThemeMatch themeFromText(std::string const& text);

// Names of the built-in presets, for the picker in the popup.
std::vector<std::string> presetNames();

} // namespace lad
