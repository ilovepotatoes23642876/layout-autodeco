#pragma once

// A plain description of a GD object, and conversion to the level-string
// format that LevelEditorLayer::createObjectsFromString understands.
//
// Coordinates are level-string coordinates: the ground is y = 0 and one grid
// block is 30 units, so the first row of blocks sits at y = 15.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace lad {

constexpr double kBlock = 30.0;

// Column / row (grid cell) -> level-string coordinates of the cell center.
inline double cellX(int col) { return col * kBlock + kBlock / 2.0; }
inline double cellY(int row) { return row * kBlock + kBlock / 2.0; }

// Object IDs we use. Names come from the community object database
// (gd-info-explorer) and gd.py's enums.
namespace ids {
    // gameplay
    constexpr int Block = 1;           // "Black Gradient Square" (the classic block)
    constexpr int Spike = 8;           // "Black Gradient Spike"
    constexpr int YellowOrb = 36;
    // portals
    constexpr int CubePortal = 12;
    constexpr int ShipPortal = 13;
    constexpr int BallPortal = 47;
    constexpr int UfoPortal = 111;
    constexpr int WavePortal = 660;
    constexpr int RobotPortal = 745;
    constexpr int SpiderPortal = 1331;
    constexpr int SwingPortal = 1933;
    constexpr int SpeedSlow = 200;     // 0.5x
    constexpr int SpeedNormal = 201;   // 1x
    constexpr int SpeedFast = 202;     // 2x
    constexpr int SpeedFaster = 203;   // 3x
    constexpr int SpeedFastest = 1334; // 4x
    // glow
    constexpr int GlowStraight = 503;  // "Straight Medium Glow"
}

// Custom color channels used by this mod. High numbers so they are unlikely
// to clash with channels the creator already uses.
namespace channels {
    constexpr int BG = 1000;
    constexpr int Ground = 1001;
    constexpr int Line = 1002;
    constexpr int Line3D = 1003;
    constexpr int Obj = 1004;
    constexpr int Ground2 = 1009;
    constexpr int Middle = 1013;
    constexpr int Middle2 = 1014;

    constexpr int Blocks = 991;   // generated layout blocks
    constexpr int Spikes = 992;   // generated layout hazards
    constexpr int Glow = 993;
    constexpr int SurfaceDeco = 994;
    constexpr int AirDeco = 995;
    constexpr int BackDeco = 996;
    constexpr int Accent = 997;
}

// Every object Auto Deco places gets this group, so a second run can find and
// replace the previous decoration.
constexpr int kDecoGroup = 9997;
// Every object the layout generator places gets this group (handy for
// selecting the whole generated layout in the editor).
constexpr int kLayoutGroup = 9996;

struct GDObject {
    int id = 0;
    double x = 0.0;
    double y = 0.0;
    double rotation = 0.0;
    bool flipX = false;
    bool flipY = false;
    double scale = 1.0;
    int mainColor = 0;   // 0 = object default
    int detailColor = 0; // 0 = object default
    int zLayer = 0;      // 0 = default; see ZLayer values below
    int zOrder = 0;      // 0 = default
    bool highDetail = false;
    std::vector<int> groups;
};

// GD z layers (key 24)
namespace zlayer {
    constexpr int B5 = -5;
    constexpr int B4 = -3;
    constexpr int B3 = -1;
    constexpr int B2 = 1;
    constexpr int B1 = 3;
    constexpr int T1 = 5;
}

// Formats a number the way GD writes them: integers without a decimal point,
// otherwise up to 3 decimals. Locale independent.
inline std::string formatNumber(double value) {
    bool negative = value < 0;
    double absValue = negative ? -value : value;
    long long scaled = static_cast<long long>(absValue * 1000.0 + 0.5);
    long long whole = scaled / 1000;
    long long frac = scaled % 1000;
    std::string out;
    if (negative && scaled != 0) out += '-';
    out += std::to_string(whole);
    if (frac != 0) {
        char digits[4] = {
            static_cast<char>('0' + (frac / 100) % 10),
            static_cast<char>('0' + (frac / 10) % 10),
            static_cast<char>('0' + frac % 10),
            0
        };
        std::string f(digits);
        while (!f.empty() && f.back() == '0') f.pop_back();
        out += '.';
        out += f;
    }
    return out;
}

inline std::string toObjectString(GDObject const& o) {
    std::string s;
    s.reserve(64);
    s += "1,"; s += std::to_string(o.id);
    s += ",2,"; s += formatNumber(o.x);
    s += ",3,"; s += formatNumber(o.y);
    if (o.flipX) s += ",4,1";
    if (o.flipY) s += ",5,1";
    if (o.rotation != 0.0) { s += ",6,"; s += formatNumber(o.rotation); }
    if (o.mainColor != 0) { s += ",21,"; s += std::to_string(o.mainColor); }
    if (o.detailColor != 0) { s += ",22,"; s += std::to_string(o.detailColor); }
    if (o.zLayer != 0) { s += ",24,"; s += std::to_string(o.zLayer); }
    if (o.zOrder != 0) { s += ",25,"; s += std::to_string(o.zOrder); }
    if (o.scale != 1.0) { s += ",32,"; s += formatNumber(o.scale); }
    if (!o.groups.empty()) {
        s += ",57,";
        for (size_t i = 0; i < o.groups.size(); i++) {
            if (i) s += '.';
            s += std::to_string(o.groups[i]);
        }
    }
    if (o.highDetail) s += ",103,1";
    return s;
}

// Joins objects into a string for createObjectsFromString ("obj;obj;obj;").
inline std::string toObjectsString(std::vector<GDObject> const& objects) {
    std::string out;
    out.reserve(objects.size() * 48);
    for (auto const& o : objects) {
        out += toObjectString(o);
        out += ';';
    }
    return out;
}

struct RGB {
    uint8_t r = 255, g = 255, b = 255;
};

} // namespace lad
