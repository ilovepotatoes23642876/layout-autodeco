#include "Theme.hpp"
#include "Rng.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>

namespace lad {

namespace {

constexpr RGB rgb(int r, int g, int b) {
    return RGB{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
}

// ---------------------------------------------------------------------------
// HSV helpers
// ---------------------------------------------------------------------------

struct HSV {
    double h = 0; // 0..360
    double s = 0; // 0..1
    double v = 0; // 0..1
};

HSV toHSV(RGB c) {
    double r = c.r / 255.0, g = c.g / 255.0, b = c.b / 255.0;
    double mx = std::max({r, g, b}), mn = std::min({r, g, b});
    double d = mx - mn;
    HSV out;
    out.v = mx;
    out.s = mx <= 0 ? 0 : d / mx;
    if (d <= 1e-9) out.h = 0;
    else if (mx == r) out.h = 60.0 * std::fmod((g - b) / d + 6.0, 6.0);
    else if (mx == g) out.h = 60.0 * ((b - r) / d + 2.0);
    else out.h = 60.0 * ((r - g) / d + 4.0);
    return out;
}

RGB fromHSV(HSV c) {
    double h = std::fmod(std::fmod(c.h, 360.0) + 360.0, 360.0);
    double s = std::clamp(c.s, 0.0, 1.0), v = std::clamp(c.v, 0.0, 1.0);
    double k = v * s;
    double x = k * (1 - std::fabs(std::fmod(h / 60.0, 2.0) - 1));
    double m = v - k;
    double r = 0, g = 0, b = 0;
    if (h < 60) { r = k; g = x; }
    else if (h < 120) { r = x; g = k; }
    else if (h < 180) { g = k; b = x; }
    else if (h < 240) { g = x; b = k; }
    else if (h < 300) { r = x; b = k; }
    else { r = k; b = x; }
    auto to8 = [](double f) { return static_cast<uint8_t>(std::clamp(std::lround(f * 255.0), 0L, 255L)); };
    return RGB{to8(r + m), to8(g + m), to8(b + m)};
}

RGB hsv(double h, double s, double v) { return fromHSV(HSV{h, s, v}); }

RGB withHue(RGB c, double hue, double minSat, double minVal) {
    HSV x = toHSV(c);
    x.h = hue;
    x.s = std::max(x.s, minSat);
    x.v = std::max(x.v, minVal);
    return fromHSV(x);
}

RGB scaleValue(RGB c, double f) {
    HSV x = toHSV(c);
    x.v = std::clamp(x.v * f, 0.0, 1.0);
    return fromHSV(x);
}

RGB mix(RGB a, RGB b, double t) {
    auto m = [t](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(std::clamp(std::lround(x + (y - x) * t), 0L, 255L));
    };
    return RGB{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)};
}

RGB grey(RGB c) {
    int l = static_cast<int>(std::lround(0.3 * c.r + 0.59 * c.g + 0.11 * c.b));
    return rgb(l, l, l);
}

// ---------------------------------------------------------------------------
// Presets
// ---------------------------------------------------------------------------

struct Preset {
    Theme theme;
    std::vector<std::string_view> keywords;
};

std::vector<Preset> const& presets() {
    static const std::vector<Preset> list = [] {
        std::vector<Preset> p;

        auto add = [&p](Theme t, std::vector<std::string_view> keys) {
            p.push_back(Preset{std::move(t), std::move(keys)});
        };

        {
            Theme t;
            t.name = "Classic";
            t.bg = rgb(40, 125, 255); t.ground = rgb(0, 102, 255); t.ground2 = rgb(0, 80, 200);
            t.line = rgb(255, 255, 255); t.middle = rgb(0, 90, 220); t.middle2 = rgb(0, 70, 180);
            t.outline = rgb(255, 255, 255); t.spike = rgb(255, 255, 255); t.glow = rgb(180, 220, 255);
            t.deco = rgb(255, 255, 255); t.air = rgb(255, 255, 255); t.back = rgb(255, 255, 255);
            t.backOpacity = 0.18f;
            t.surfaceDeco = {15, 16, 17};
            t.hangingFlipDeco = {18, 19, 20, 21};
            t.airDeco = {50, 51, 54};
            t.backDeco = {497, 236};
            add(t, {"classic", "default", "normal", "stereo", "madness", "basic", "original", "old", "oldschool"});
        }
        {
            Theme t;
            t.name = "Neon";
            t.bg = rgb(8, 0, 24); t.ground = rgb(14, 0, 40); t.ground2 = rgb(60, 0, 120);
            t.line = rgb(0, 255, 255); t.middle = rgb(30, 0, 70); t.middle2 = rgb(60, 0, 110);
            t.outline = rgb(0, 255, 255); t.spike = rgb(255, 0, 200); t.glow = rgb(0, 200, 255);
            t.deco = rgb(255, 0, 220); t.air = rgb(140, 60, 255); t.back = rgb(255, 0, 200);
            t.backOpacity = 0.25f;
            t.surfaceDeco = {15, 16, 17, 190};
            t.airDeco = {50, 51, 53, 60, 3807, 3805};
            t.backDeco = {497, 236, 1888};
            t.rotateAir = true;
            add(t, {"neon", "glow", "glowing", "cyber", "cyberpunk", "city", "electric", "club", "disco",
                    "laser", "lasers", "techno", "rave", "edm", "party", "lights"});
        }
        {
            Theme t;
            t.name = "Lava";
            t.bg = rgb(55, 6, 0); t.ground = rgb(35, 0, 0); t.ground2 = rgb(110, 20, 0);
            t.line = rgb(255, 140, 0); t.middle = rgb(80, 10, 0); t.middle2 = rgb(120, 30, 0);
            t.outline = rgb(255, 100, 0); t.spike = rgb(255, 210, 0); t.glow = rgb(255, 90, 0);
            t.deco = rgb(255, 140, 0); t.air = rgb(255, 80, 0); t.back = rgb(255, 50, 0);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {2034, 2865, 921};
            t.groundDeco = {2034, 2864};
            t.hangingFlipDeco = {18, 19, 20, 21};
            t.airDeco = {3826, 3825, 1887};
            t.backDeco = {1888, 497};
            add(t, {"lava", "fire", "hell", "volcano", "volcanic", "magma", "inferno", "flame", "flames",
                    "burning", "burn", "hot", "heat", "nether", "molten", "fiery", "ember", "embers"});
        }
        {
            Theme t;
            t.name = "Ice";
            t.bg = rgb(110, 170, 240); t.ground = rgb(190, 225, 255); t.ground2 = rgb(140, 195, 250);
            t.line = rgb(255, 255, 255); t.middle = rgb(150, 200, 250); t.middle2 = rgb(180, 215, 255);
            t.outline = rgb(225, 245, 255); t.spike = rgb(90, 190, 255); t.glow = rgb(200, 240, 255);
            t.deco = rgb(255, 255, 255); t.air = rgb(255, 255, 255); t.back = rgb(255, 255, 255);
            t.backOpacity = 0.35f;
            t.surfaceDeco = {1496};
            t.groundDeco = {1496};
            t.hangingFlipDeco = {18, 19, 20, 21};
            t.airDeco = {3814, 49, 1887};
            t.backDeco = {130, 222};
            t.rotateAir = true;
            add(t, {"ice", "icy", "snow", "snowy", "winter", "frost", "frosty", "frozen", "cold", "christmas",
                    "xmas", "glacier", "arctic", "polar", "blizzard", "freeze", "freezing", "crystal", "crystals"});
        }
        {
            Theme t;
            t.name = "Forest";
            t.bg = rgb(60, 150, 90); t.ground = rgb(30, 85, 30); t.ground2 = rgb(70, 130, 40);
            t.line = rgb(190, 255, 140); t.middle = rgb(40, 110, 50); t.middle2 = rgb(60, 140, 60);
            t.outline = rgb(160, 255, 110); t.spike = rgb(235, 255, 220); t.glow = rgb(190, 255, 130);
            t.deco = rgb(110, 210, 70); t.air = rgb(255, 255, 190); t.back = rgb(170, 240, 170);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {406, 407, 408, 414, 906, 940, 941, 942, 907, 908, 909, 910, 939, 1919, 1920, 1921};
            t.groundDeco = {406, 407, 408, 414, 906, 940, 941, 942, 939};
            t.hangingDeco = {41};
            t.airDeco = {1887, 3866, 3868};
            t.backDeco = {222, 223, 130};
            add(t, {"forest", "nature", "jungle", "grass", "grassy", "tree", "trees", "wood", "woods", "woodland",
                    "garden", "meadow", "plant", "plants", "leaf", "leaves", "spring", "flower", "flowers",
                    "park", "field", "fields", "rainforest", "earth", "natural", "fairy", "elf"});
        }
        {
            Theme t;
            t.name = "Space";
            t.bg = rgb(8, 4, 35); t.ground = rgb(18, 8, 55); t.ground2 = rgb(50, 20, 110);
            t.line = rgb(200, 160, 255); t.middle = rgb(30, 10, 70); t.middle2 = rgb(50, 20, 100);
            t.outline = rgb(190, 140, 255); t.spike = rgb(255, 255, 255); t.glow = rgb(150, 110, 255);
            t.deco = rgb(255, 255, 255); t.air = rgb(255, 255, 255); t.back = rgb(130, 90, 255);
            t.backOpacity = 0.3f;
            t.airDeco = {3804, 3827, 54, 3841, 3843, 1887, 2875};
            t.backDeco = {1888, 497, 236};
            t.rotateAir = true;
            add(t, {"space", "galaxy", "galactic", "cosmic", "cosmos", "star", "stars", "starry", "planet",
                    "planets", "universe", "nebula", "astro", "astronaut", "moon", "alien", "aliens", "orbit",
                    "outer", "interstellar", "solar", "meteor", "comet", "ufo"});
        }
        {
            Theme t;
            t.name = "Candy";
            t.bg = rgb(255, 180, 215); t.ground = rgb(255, 120, 175); t.ground2 = rgb(255, 160, 200);
            t.line = rgb(255, 255, 255); t.middle = rgb(255, 150, 200); t.middle2 = rgb(255, 190, 225);
            t.outline = rgb(255, 255, 255); t.spike = rgb(255, 70, 140); t.glow = rgb(255, 225, 240);
            t.deco = rgb(255, 110, 175); t.air = rgb(255, 255, 255); t.back = rgb(255, 255, 255);
            t.backOpacity = 0.4f;
            t.surfaceDeco = {52, 907, 908, 909};
            t.groundDeco = {909, 910};
            t.airDeco = {3821, 52, 936, 938};
            t.backDeco = {937, 222};
            add(t, {"candy", "sweet", "sweets", "sugar", "pastel", "cute", "kawaii", "love", "valentine",
                    "valentines", "heart", "hearts", "bubblegum", "cotton", "cake", "dessert", "princess",
                    "lollipop", "cupcake", "unicorn"});
        }
        {
            Theme t;
            t.name = "Spooky";
            t.bg = rgb(28, 8, 38); t.ground = rgb(16, 0, 22); t.ground2 = rgb(60, 20, 60);
            t.line = rgb(255, 120, 0); t.middle = rgb(40, 10, 50); t.middle2 = rgb(60, 15, 70);
            t.outline = rgb(255, 120, 0); t.spike = rgb(190, 255, 90); t.glow = rgb(255, 100, 0);
            t.deco = rgb(150, 255, 80); t.air = rgb(210, 200, 255); t.back = rgb(255, 130, 0);
            t.backOpacity = 0.35f;
            t.surfaceDeco = {1596, 1597, 123, 124, 125, 126};
            t.groundDeco = {1596, 1597, 126, 127};
            t.hangingDeco = {41, 106, 107, 110};
            t.hangingFlipDeco = {18, 19, 20, 21};
            t.airDeco = {3840, 3834, 48, 49};
            t.backDeco = {1888, 130};
            add(t, {"spooky", "halloween", "horror", "ghost", "ghosts", "haunted", "creepy", "scary",
                    "graveyard", "cemetery", "skull", "skulls", "zombie", "zombies", "witch", "pumpkin",
                    "nightmare", "evil", "death", "dead", "undead", "vampire", "blood", "bones", "grave",
                    "cursed", "demonic", "doom"});
        }
        {
            Theme t;
            t.name = "Desert";
            t.bg = rgb(255, 195, 115); t.ground = rgb(215, 150, 75); t.ground2 = rgb(240, 185, 105);
            t.line = rgb(255, 240, 200); t.middle = rgb(230, 165, 90); t.middle2 = rgb(245, 190, 120);
            t.outline = rgb(255, 225, 160); t.spike = rgb(150, 70, 25); t.glow = rgb(255, 235, 170);
            t.deco = rgb(175, 115, 55); t.air = rgb(255, 250, 215); t.back = rgb(255, 245, 190);
            t.backOpacity = 0.35f;
            t.surfaceDeco = {1496, 1473, 126, 127};
            t.groundDeco = {1496, 1473};
            t.airDeco = {3835, 49};
            t.backDeco = {1888};
            add(t, {"desert", "sand", "sandy", "dune", "dunes", "egypt", "egyptian", "pyramid", "pyramids",
                    "sahara", "canyon", "western", "west", "cactus", "dry", "safari", "mesa", "savanna"});
        }
        {
            Theme t;
            t.name = "Ocean";
            t.bg = rgb(0, 55, 115); t.ground = rgb(0, 35, 85); t.ground2 = rgb(0, 85, 135);
            t.line = rgb(110, 225, 255); t.middle = rgb(0, 60, 120); t.middle2 = rgb(0, 80, 140);
            t.outline = rgb(90, 225, 255); t.spike = rgb(255, 255, 255); t.glow = rgb(0, 200, 255);
            t.deco = rgb(0, 240, 190); t.air = rgb(190, 240, 255); t.back = rgb(0, 160, 255);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {907, 908, 909, 1919, 1920, 1921};
            t.groundDeco = {909, 910, 1496};
            t.hangingDeco = {41};
            t.airDeco = {3807, 3802, 51, 3830};
            t.backDeco = {236, 497};
            add(t, {"ocean", "sea", "water", "underwater", "deep", "abyss", "coral", "reef", "beach", "fish",
                    "mermaid", "lagoon", "tropical", "island", "river", "lake", "bubble", "bubbles", "marine",
                    "aquatic", "shark", "atlantis", "submarine"});
        }
        {
            Theme t;
            t.name = "Retro";
            t.bg = rgb(45, 0, 70); t.ground = rgb(255, 0, 150); t.ground2 = rgb(120, 0, 130);
            t.line = rgb(0, 255, 255); t.middle = rgb(80, 0, 110); t.middle2 = rgb(140, 0, 140);
            t.outline = rgb(255, 60, 210); t.spike = rgb(0, 255, 255); t.glow = rgb(255, 0, 200);
            t.deco = rgb(255, 160, 0); t.air = rgb(0, 255, 255); t.back = rgb(255, 130, 0);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {15, 16, 17};
            t.airDeco = {53, 1766, 3803, 3805};
            t.backDeco = {1888, 497};
            t.rotateAir = true;
            add(t, {"retro", "synthwave", "synth", "vaporwave", "80s", "1980s", "arcade", "outrun", "sunset",
                    "miami", "vhs", "pixel", "8bit", "chiptune", "vintage"});
        }
        {
            Theme t;
            t.name = "Factory";
            t.bg = rgb(40, 45, 55); t.ground = rgb(28, 30, 36); t.ground2 = rgb(65, 70, 80);
            t.line = rgb(0, 200, 255); t.middle = rgb(50, 55, 65); t.middle2 = rgb(70, 75, 85);
            t.outline = rgb(185, 195, 205); t.spike = rgb(255, 70, 60); t.glow = rgb(0, 180, 255);
            t.deco = rgb(150, 160, 170); t.air = rgb(0, 210, 255); t.back = rgb(95, 105, 115);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {85, 86, 87, 97, 15, 16};
            t.hangingDeco = {41, 106, 107, 110};
            t.airDeco = {1765, 1767, 3820};
            t.backDeco = {85, 678, 497};
            t.rotateAir = true;
            add(t, {"factory", "mechanical", "machine", "machines", "machinery", "industrial", "industry",
                    "robot", "robots", "tech", "technology", "metal", "metallic", "steel", "steampunk", "gear",
                    "gears", "lab", "laboratory", "scifi", "sci", "futuristic", "future", "computer", "digital",
                    "circuit", "mech", "engine", "clockwork"});
        }
        {
            Theme t;
            t.name = "Sky";
            t.bg = rgb(125, 195, 255); t.ground = rgb(255, 255, 255); t.ground2 = rgb(215, 235, 255);
            t.line = rgb(255, 230, 120); t.middle = rgb(190, 225, 255); t.middle2 = rgb(220, 240, 255);
            t.outline = rgb(255, 255, 255); t.spike = rgb(255, 195, 80); t.glow = rgb(255, 250, 200);
            t.deco = rgb(255, 255, 255); t.air = rgb(255, 255, 255); t.back = rgb(255, 255, 255);
            t.backOpacity = 0.4f;
            t.airDeco = {129, 131, 223, 224, 54};
            t.backDeco = {130, 222, 937};
            add(t, {"sky", "heaven", "heavenly", "cloud", "clouds", "cloudy", "angel", "angels", "paradise",
                    "airy", "sunny", "divine", "holy", "celestial", "flying", "birds"});
        }
        {
            Theme t;
            t.name = "Toxic";
            t.bg = rgb(18, 38, 8); t.ground = rgb(35, 65, 0); t.ground2 = rgb(75, 115, 0);
            t.line = rgb(185, 255, 0); t.middle = rgb(30, 55, 5); t.middle2 = rgb(50, 80, 10);
            t.outline = rgb(150, 255, 0); t.spike = rgb(255, 255, 0); t.glow = rgb(150, 255, 0);
            t.deco = rgb(100, 255, 50); t.air = rgb(205, 255, 0); t.back = rgb(120, 255, 0);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {1919, 1920, 1921, 2029};
            t.groundDeco = {1919, 1920};
            t.hangingFlipDeco = {18, 19, 20};
            t.airDeco = {3830, 3829, 3802};
            t.backDeco = {1888, 497};
            add(t, {"toxic", "poison", "poisonous", "acid", "acidic", "slime", "slimy", "radioactive",
                    "nuclear", "sewer", "swamp", "goo", "venom", "waste", "biohazard", "mutant"});
        }
        {
            Theme t;
            t.name = "Gold";
            t.bg = rgb(40, 20, 0); t.ground = rgb(60, 38, 0); t.ground2 = rgb(125, 85, 0);
            t.line = rgb(255, 215, 0); t.middle = rgb(70, 45, 0); t.middle2 = rgb(100, 70, 0);
            t.outline = rgb(255, 215, 0); t.spike = rgb(255, 240, 150); t.glow = rgb(255, 200, 50);
            t.deco = rgb(255, 215, 0); t.air = rgb(255, 235, 130); t.back = rgb(255, 200, 0);
            t.backOpacity = 0.3f;
            t.surfaceDeco = {190, 134};
            t.airDeco = {1519, 54, 3804};
            t.backDeco = {1888, 497};
            add(t, {"golden", "royal", "luxury", "king", "queen", "palace", "treasure", "rich", "money",
                    "crown", "temple", "castle", "kingdom", "majestic", "jewel", "jewels"});
        }
        {
            Theme t;
            t.name = "Monochrome";
            t.bg = rgb(0, 0, 0); t.ground = rgb(0, 0, 0); t.ground2 = rgb(25, 25, 25);
            t.line = rgb(255, 255, 255); t.middle = rgb(10, 10, 10); t.middle2 = rgb(20, 20, 20);
            t.outline = rgb(255, 255, 255); t.spike = rgb(255, 255, 255); t.glow = rgb(255, 255, 255);
            t.deco = rgb(230, 230, 230); t.air = rgb(200, 200, 200); t.back = rgb(255, 255, 255);
            t.backOpacity = 0.15f;
            t.surfaceDeco = {15, 16, 17};
            t.hangingFlipDeco = {18, 19, 20, 21};
            t.airDeco = {51, 3807};
            t.backDeco = {497, 236};
            add(t, {"monochrome", "mono", "shadow", "shadows", "void", "grayscale", "greyscale", "noir",
                    "silhouette", "blackandwhite", "bw", "empty"});
        }
        return p;
    }();
    return list;
}

// ---------------------------------------------------------------------------
// Text parsing
// ---------------------------------------------------------------------------

std::vector<std::string> tokenize(std::string const& text) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : text) {
        unsigned char u = static_cast<unsigned char>(ch);
        if (std::isalnum(u)) {
            cur += static_cast<char>(std::tolower(u));
        } else if (!cur.empty()) {
            out.push_back(cur);
            cur.clear();
        }
    }
    if (!cur.empty()) out.push_back(cur);

    // simple plural / suffix folding so "flames" and "lava's" still match
    std::vector<std::string> extra;
    for (auto const& t : out) {
        if (t.size() > 3 && t.back() == 's') extra.push_back(t.substr(0, t.size() - 1));
    }
    out.insert(out.end(), extra.begin(), extra.end());
    return out;
}

struct ColorWord {
    std::string_view word;
    double hue;
};

constexpr ColorWord kColorWords[] = {
    {"red", 0}, {"crimson", 350}, {"scarlet", 5}, {"orange", 28}, {"amber", 40}, {"yellow", 55},
    {"gold", 45}, {"lime", 90}, {"green", 125}, {"emerald", 145}, {"mint", 155}, {"teal", 175},
    {"turquoise", 178}, {"cyan", 185}, {"aqua", 190}, {"azure", 205}, {"blue", 220}, {"navy", 230},
    {"indigo", 255}, {"lavender", 265}, {"violet", 270}, {"purple", 275}, {"magenta", 305},
    {"pink", 330}, {"rose", 340},
};

bool contains(std::vector<std::string> const& tokens, std::string_view word) {
    for (auto const& t : tokens) if (t == word) return true;
    return false;
}

// Recolors the accent parts of a theme toward a hue, keeping it readable.
void applyHue(Theme& t, double hue, bool keepBackground) {
    t.outline = withHue(t.outline, hue, 0.55, 0.85);
    t.glow = withHue(t.glow, hue, 0.6, 0.9);
    t.line = withHue(t.line, hue, 0.45, 0.9);
    t.deco = withHue(t.deco, hue, 0.5, 0.8);
    t.back = withHue(t.back, hue, 0.5, 0.8);
    if (!keepBackground) {
        HSV bg = toHSV(t.bg);
        t.bg = hsv(hue, std::max(bg.s, 0.6), bg.v);
        HSV g = toHSV(t.ground);
        t.ground = hsv(hue, std::max(g.s, 0.6), g.v);
        HSV g2 = toHSV(t.ground2);
        t.ground2 = hsv(hue, std::max(g2.s, 0.55), g2.v);
        t.middle = hsv(hue, std::max(toHSV(t.middle).s, 0.55), toHSV(t.middle).v);
        t.middle2 = hsv(hue, std::max(toHSV(t.middle2).s, 0.55), toHSV(t.middle2).v);
    }
}

void applySecondHue(Theme& t, double hue) {
    t.spike = withHue(t.spike, hue, 0.55, 0.9);
    t.air = withHue(t.air, hue, 0.45, 0.9);
}

void darken(Theme& t, double f) {
    t.bg = scaleValue(t.bg, f);
    t.ground = scaleValue(t.ground, f);
    t.ground2 = scaleValue(t.ground2, f);
    t.middle = scaleValue(t.middle, f);
    t.middle2 = scaleValue(t.middle2, f);
}

void lighten(Theme& t, double f) {
    RGB white = rgb(255, 255, 255);
    t.bg = mix(t.bg, white, f);
    t.ground = mix(t.ground, white, f * 0.8);
    t.ground2 = mix(t.ground2, white, f * 0.8);
    t.middle = mix(t.middle, white, f);
    t.middle2 = mix(t.middle2, white, f);
}

Theme proceduralTheme(double hue, bool dark, uint64_t bits) {
    Theme t;
    t.name = "Custom";
    if (dark) {
        t.bg = hsv(hue, 0.75, 0.2);
        t.ground = hsv(hue, 0.8, 0.12);
        t.ground2 = hsv(hue, 0.7, 0.3);
        t.middle = hsv(hue, 0.75, 0.25);
        t.middle2 = hsv(hue, 0.7, 0.32);
    } else {
        t.bg = hsv(hue, 0.55, 0.85);
        t.ground = hsv(hue, 0.65, 0.6);
        t.ground2 = hsv(hue, 0.55, 0.75);
        t.middle = hsv(hue, 0.5, 0.75);
        t.middle2 = hsv(hue, 0.45, 0.8);
    }
    t.line = hsv(hue, 0.3, 1.0);
    t.outline = hsv(hue, 0.45, 1.0);
    t.spike = hsv(hue + 180, 0.55, 1.0);
    t.glow = hsv(hue, 0.65, 1.0);
    t.deco = hsv(hue + 30, 0.6, 1.0);
    t.air = hsv(hue - 30, 0.4, 1.0);
    t.back = hsv(hue, 0.5, 1.0);
    t.backOpacity = dark ? 0.25f : 0.35f;

    // pick decoration styles from the text's hash so the same text always
    // gives the same look
    static const std::vector<std::vector<int>> surfacePools = {
        {15, 16, 17}, {406, 407, 408, 414, 907, 908, 909}, {85, 86, 87, 97}, {1496, 1473}, {190, 134}, {}
    };
    static const std::vector<std::vector<int>> airPools = {
        {50, 51, 53, 54}, {3804, 3827, 1887}, {3802, 3807, 51}, {129, 131, 223}, {3803, 3805, 1766}, {52, 3821}
    };
    static const std::vector<std::vector<int>> backPools = {
        {497, 236}, {1888, 497}, {130, 222}, {85, 678}
    };
    t.surfaceDeco = surfacePools[bits % surfacePools.size()];
    t.airDeco = airPools[(bits >> 8) % airPools.size()];
    t.backDeco = backPools[(bits >> 16) % backPools.size()];
    if ((bits >> 24) & 1) t.hangingFlipDeco = {18, 19, 20, 21};
    t.rotateAir = ((bits >> 25) & 1) != 0;
    return t;
}

} // namespace

std::vector<std::string> presetNames() {
    std::vector<std::string> names;
    for (auto const& p : presets()) names.push_back(p.theme.name);
    return names;
}

ThemeMatch themeFromText(std::string const& text) {
    ThemeMatch result;
    auto tokens = tokenize(text);

    // join everything for multi-word phrases
    std::string joined;
    for (auto const& t : tokens) joined += t;

    // intensity hints
    for (auto w : {"minimal", "simple", "clean", "subtle", "little", "few", "calm"}) {
        if (contains(tokens, w)) result.intensityHint = -1;
    }
    for (auto w : {"lots", "lot", "heavy", "crazy", "insane", "extreme", "max", "maximum", "busy", "chaotic", "epic"}) {
        if (contains(tokens, w)) result.intensityHint = 1;
    }

    // best preset by keyword hits
    auto const& list = presets();
    int bestIndex = -1;
    int bestScore = 0;
    for (size_t i = 0; i < list.size(); i++) {
        int score = 0;
        for (auto const& key : list[i].keywords) {
            if (contains(tokens, key)) score += 2;
        }
        // whole-name match counts extra (e.g. typing the preset name)
        std::string lowerName;
        for (char ch : list[i].theme.name) lowerName += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (contains(tokens, lowerName)) score += 1;
        if (score > bestScore) {
            bestScore = score;
            bestIndex = static_cast<int>(i);
        }
    }
    if (joined.find("blackandwhite") != std::string::npos) {
        for (size_t i = 0; i < list.size(); i++) {
            if (list[i].theme.name == "Monochrome") { bestIndex = static_cast<int>(i); bestScore = 10; }
        }
    }

    // color words, in the order they were typed
    std::vector<double> hues;
    std::vector<std::string> colorNames;
    for (auto const& tok : tokens) {
        for (auto const& cw : kColorWords) {
            if (tok == cw.word) {
                bool dup = false;
                for (auto const& n : colorNames) if (n == tok) dup = true;
                if (!dup) {
                    hues.push_back(cw.hue);
                    colorNames.push_back(tok);
                }
            }
        }
    }
    bool wantWhite = contains(tokens, "white");
    bool wantBlack = contains(tokens, "black");
    bool wantGrey = contains(tokens, "grey") || contains(tokens, "gray") || contains(tokens, "silver");
    bool rainbow = contains(tokens, "rainbow") || contains(tokens, "colorful") || contains(tokens, "colourful");
    bool dark = contains(tokens, "dark") || contains(tokens, "night") || contains(tokens, "midnight") ||
                contains(tokens, "nighttime") || wantBlack;
    bool light = contains(tokens, "light") || contains(tokens, "bright") || contains(tokens, "day") ||
                 contains(tokens, "daytime");

    uint64_t h = hashString(joined.empty() ? std::string_view("auto deco") : std::string_view(joined));

    Theme theme;
    if (bestIndex >= 0) {
        theme = list[static_cast<size_t>(bestIndex)].theme;
        if (!hues.empty()) {
            // e.g. "blue lava": keep lava's dark background, recolor the accents
            applyHue(theme, hues[0], true);
            if (hues.size() > 1) applySecondHue(theme, hues[1]);
        }
    } else if (!hues.empty()) {
        theme = proceduralTheme(hues[0], !light, h);
        if (hues.size() > 1) applySecondHue(theme, hues[1]);
        result.procedural = true;
    } else if (wantWhite || wantGrey || wantBlack || rainbow) {
        theme = proceduralTheme(static_cast<double>(h % 360), !light, h);
        result.procedural = true;
    } else {
        // Nothing we recognise: make a stable palette out of the text itself.
        double hue = static_cast<double>(h % 360);
        bool isDark = ((h >> 40) % 10) < 7; // mostly dark backgrounds, they show deco best
        theme = proceduralTheme(hue, isDark, h);
        result.procedural = true;
    }

    if (wantWhite && !wantBlack) {
        theme.outline = rgb(255, 255, 255);
        theme.glow = rgb(255, 255, 255);
        theme.line = rgb(255, 255, 255);
        theme.deco = rgb(255, 255, 255);
    }
    if (wantGrey) {
        theme.bg = grey(theme.bg);
        theme.ground = grey(theme.ground);
        theme.ground2 = grey(theme.ground2);
        theme.middle = grey(theme.middle);
        theme.middle2 = grey(theme.middle2);
    }
    if (rainbow) {
        double base = static_cast<double>(h % 360);
        theme.outline = hsv(base, 0.6, 1.0);
        theme.glow = hsv(base + 60, 0.7, 1.0);
        theme.deco = hsv(base + 120, 0.7, 1.0);
        theme.air = hsv(base + 180, 0.6, 1.0);
        theme.spike = hsv(base + 240, 0.6, 1.0);
        theme.back = hsv(base + 300, 0.6, 1.0);
        theme.line = hsv(base + 30, 0.5, 1.0);
    }
    if (dark && !light) darken(theme, 0.5);
    if (light && !dark) lighten(theme, 0.35);

    // a readable name for the notification, e.g. "Lava (blue)"
    if (!result.procedural && !colorNames.empty()) {
        theme.name += " (" + colorNames[0];
        if (colorNames.size() > 1) theme.name += " + " + colorNames[1];
        theme.name += ")";
    } else if (result.procedural && !colorNames.empty()) {
        theme.name = "Custom " + colorNames[0];
    } else if (result.procedural && rainbow) {
        theme.name = "Rainbow";
    }

    result.theme = std::move(theme);
    return result;
}

} // namespace lad
