#include "AutoDeco.hpp"
#include "Rng.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace lad {

namespace {

// GameObjectType values (see Geode's Enums.hpp)
constexpr int kTypeSolid = 0;
constexpr int kTypeHazard = 2;
constexpr int kTypeAnimatedHazard = 47;

// Portals and similar tall objects: reserve the rows around them too.
bool isTallType(int type) {
    switch (type) {
        case 3: case 4: case 5: case 6: case 14: case 15: case 16: case 17: case 18:
        case 19: case 23: case 24: case 26: case 27: case 28: case 33: case 41: case 42:
            return true;
        default:
            return false;
    }
}

int64_t cellKey(int col, int row) {
    return (static_cast<int64_t>(col) << 32) ^ static_cast<int64_t>(static_cast<uint32_t>(row));
}

struct Grid {
    std::unordered_set<int64_t> solid;
    std::unordered_set<int64_t> occupied; // any object at all
    std::unordered_set<int64_t> hazard;
    std::unordered_set<int64_t> taken;    // our own deco (front layers)
    std::unordered_set<int64_t> glow;     // our own glow (back layer)

    bool isSolid(int c, int r) const { return solid.count(cellKey(c, r)) != 0; }
    bool isOccupied(int c, int r) const { return occupied.count(cellKey(c, r)) != 0; }
    bool isHazard(int c, int r) const { return hazard.count(cellKey(c, r)) != 0; }
    bool isTaken(int c, int r) const { return taken.count(cellKey(c, r)) != 0; }

    bool isFree(int c, int r) const {
        return r >= 0 && !isSolid(c, r) && !isOccupied(c, r) && !isTaken(c, r);
    }

    bool hazardNear(int c, int r, int radius) const {
        for (int dc = -radius; dc <= radius; dc++)
            for (int dr = -radius; dr <= radius; dr++)
                if (isHazard(c + dc, r + dr)) return true;
        return false;
    }

    bool areaClear(int c, int r, int radius) const {
        for (int dc = -radius; dc <= radius; dc++)
            for (int dr = -radius; dr <= radius; dr++)
                if (isSolid(c + dc, r + dr) || isOccupied(c + dc, r + dr) || isTaken(c + dc, r + dr))
                    return false;
        return true;
    }
};

struct Density {
    double surface;
    double hanging;
    double ground;
    int airStep;
    int backStep;
    bool sideGlow;
};

constexpr Density kDensity[3] = {
    {0.10, 0.10, 0.05, 10, 28, false}, // light
    {0.22, 0.20, 0.10, 6, 18, true},   // medium
    {0.35, 0.30, 0.18, 4, 12, true},   // heavy
};

double brightness(RGB c) {
    return (0.3 * c.r + 0.59 * c.g + 0.11 * c.b) / 255.0;
}

RGB darker(RGB c, double f) {
    return RGB{
        static_cast<uint8_t>(c.r * f),
        static_cast<uint8_t>(c.g * f),
        static_cast<uint8_t>(c.b * f)
    };
}

} // namespace

DecoResult autoDecorate(std::vector<LevelObject> const& level, Theme const& theme, DecoOptions const& options) {
    DecoResult result;
    Rng rng(options.seed ^ hashString(theme.name));
    Density const& density = kDensity[std::clamp(options.intensity, 0, 2)];

    // ---------------------------------------------------------------- grid
    Grid g;
    std::vector<std::pair<int, int>> cells;
    int minCol = INT_MAX, maxCol = INT_MIN, maxRow = 0;

    for (auto const& o : level) {
        if (o.isOurDeco) continue;
        int col = static_cast<int>(std::floor(o.x / kBlock));
        int row = static_cast<int>(std::floor(o.y / kBlock));
        minCol = std::min(minCol, col);
        maxCol = std::max(maxCol, col);

        double sx = std::fabs(o.scaleX), sy = std::fabs(o.scaleY);
        bool aligned = std::fabs(o.x - cellX(col)) < 3.0 && std::fabs(o.y - cellY(row)) < 3.0 &&
                       std::fabs(sx - 1.0) < 0.05 && std::fabs(sy - 1.0) < 0.05;

        int colRadius = sx > 1.2 ? static_cast<int>(std::ceil((sx - 1.0) / 2.0)) : 0;
        int rowRadius = sy > 1.2 ? static_cast<int>(std::ceil((sy - 1.0) / 2.0)) : 0;
        if (isTallType(o.type)) rowRadius = std::max(rowRadius, 1);
        colRadius = std::min(colRadius, 6);
        rowRadius = std::min(rowRadius, 6);
        for (int dc = -colRadius; dc <= colRadius; dc++)
            for (int dr = -rowRadius; dr <= rowRadius; dr++)
                g.occupied.insert(cellKey(col + dc, row + dr));

        if (o.type == kTypeSolid && aligned && row >= 0) {
            if (g.solid.insert(cellKey(col, row)).second) {
                cells.emplace_back(col, row);
                maxRow = std::max(maxRow, row);
            }
        }
        if (o.type == kTypeHazard || o.type == kTypeAnimatedHazard) {
            g.hazard.insert(cellKey(col, row));
        }
    }
    result.solidCells = static_cast<int>(cells.size());
    std::sort(cells.begin(), cells.end());

    auto addObject = [&](int id, double x, double y, double rotation, int zLayer, int zOrder,
                         int color, double scale, bool highDetail) {
        GDObject o;
        o.id = id;
        o.x = x;
        o.y = y;
        o.rotation = rotation;
        o.zLayer = zLayer;
        o.zOrder = zOrder;
        o.mainColor = color;
        o.scale = scale;
        o.highDetail = highDetail;
        o.groups = {kDecoGroup};
        result.objects.push_back(std::move(o));
    };
    auto addAtCell = [&](int id, int col, int row, double rotation, int zLayer, int zOrder,
                         int color, double scale, bool highDetail) {
        g.taken.insert(cellKey(col, row));
        addObject(id, cellX(col), cellY(row), rotation, zLayer, zOrder, color, scale, highDetail);
    };

    bool hasLevel = minCol <= maxCol;

    // ---------------------------------------------------------------- glow
    // The straight glow lights up from its bottom edge, so it is rotated to
    // face the block it hugs.
    if (hasLevel && options.glow) {
        auto tryGlow = [&](int c, int r, double rotation) {
            if (r < 0) return;
            if (g.isSolid(c, r) || g.isOccupied(c, r)) return;
            if (!g.glow.insert(cellKey(c, r)).second) return;
            addObject(ids::GlowStraight, cellX(c), cellY(r), rotation, zlayer::B2, -2,
                      channels::Glow, 1.0, false);
        };
        for (auto [c, r] : cells) tryGlow(c, r + 1, 0.0);
        for (auto [c, r] : cells) if (r >= 1) tryGlow(c, r - 1, 180.0);
        if (density.sideGlow) {
            for (auto [c, r] : cells) {
                tryGlow(c - 1, r, 270.0);
                tryGlow(c + 1, r, 90.0);
            }
        }
    }

    // ------------------------------------------------------- on top of blocks
    if (hasLevel && !theme.surfaceDeco.empty()) {
        int lastCol = INT_MIN / 2;
        int lastRow = INT_MIN / 2;
        for (auto [c, r] : cells) {
            int rr = r + 1;
            if (!g.isFree(c, rr)) continue;
            if (g.isHazard(c - 1, rr) || g.isHazard(c + 1, rr)) continue;
            if (options.intensity < 2 && lastRow == rr && std::abs(c - lastCol) <= 1) continue;
            if (!rng.chance(density.surface)) continue;
            addAtCell(rng.pick(theme.surfaceDeco), c, rr, 0.0, zlayer::B1, 2,
                      channels::SurfaceDeco, 1.0, false);
            lastCol = c;
            lastRow = rr;
        }
    }

    // ---------------------------------------------------- under the ceilings
    if (hasLevel && (!theme.hangingDeco.empty() || !theme.hangingFlipDeco.empty())) {
        for (auto [c, r] : cells) {
            int rr = r - 1;
            if (rr < 1 || !g.isFree(c, rr)) continue;
            // only in open space, never inside tight gameplay tunnels, so
            // hanging decoration can't be mistaken for hazards
            int freeBelow = 0;
            for (int k = 1; k <= 6 && rr - k >= 0; k++) {
                if (g.isSolid(c, rr - k) || g.isHazard(c, rr - k)) break;
                freeBelow++;
            }
            bool open = freeBelow >= 6;
            if (!open || g.hazardNear(c, rr, 1)) continue;
            if (!rng.chance(density.hanging)) continue;

            size_t total = theme.hangingDeco.size() + theme.hangingFlipDeco.size();
            size_t pickIndex = static_cast<size_t>(rng.range(0, static_cast<int>(total) - 1));
            if (pickIndex < theme.hangingDeco.size()) {
                addAtCell(theme.hangingDeco[pickIndex], c, rr, 0.0, zlayer::B1, 1,
                          channels::SurfaceDeco, 1.0, false);
            } else {
                addAtCell(theme.hangingFlipDeco[pickIndex - theme.hangingDeco.size()], c, rr, 180.0,
                          zlayer::B1, 1, channels::SurfaceDeco, 1.0, false);
            }
        }
    }

    // ------------------------------------------------------------ the ground
    if (hasLevel && !theme.groundDeco.empty()) {
        for (int c = minCol; c <= maxCol; c++) {
            if (!g.isFree(c, 0)) continue;
            if (g.isHazard(c - 1, 0) || g.isHazard(c + 1, 0)) continue;
            if (!rng.chance(density.ground)) continue;
            addAtCell(rng.pick(theme.groundDeco), c, 0, 0.0, zlayer::B1, 1,
                      channels::SurfaceDeco, 1.0, false);
        }
    }

    // -------------------------------------------------------- floating deco
    if (hasLevel && !theme.airDeco.empty()) {
        int top = std::max(11, maxRow + 3);
        int step = density.airStep;
        for (int c = minCol; c <= maxCol; c += step + rng.range(0, std::max(1, step / 2))) {
            for (int attempt = 0; attempt < 3; attempt++) {
                int r = rng.range(2, top);
                if (!g.areaClear(c, r, 1) || g.hazardNear(c, r, 2)) continue;
                double rotation = theme.rotateAir ? static_cast<double>(rng.range(0, 359)) : 0.0;
                addAtCell(rng.pick(theme.airDeco), c, r, rotation, zlayer::B3, 0,
                          channels::AirDeco, rng.realRange(0.7, 1.3), true);
                break;
            }
        }
    }

    // --------------------------------------------------- big background art
    if (hasLevel && !theme.backDeco.empty()) {
        int step = density.backStep;
        int c = minCol + rng.range(0, step);
        while (c <= maxCol + 8) {
            int r = rng.range(3, 9);
            double x = cellX(c) + rng.realRange(-12.0, 12.0);
            double y = cellY(r) + rng.realRange(-12.0, 12.0);
            double rotation = theme.rotateAir ? static_cast<double>(rng.range(0, 359)) : 0.0;
            addObject(rng.pick(theme.backDeco), x, y, rotation, zlayer::B5, -10,
                      channels::BackDeco, rng.realRange(2.2, 4.0), true);
            c += step + rng.range(-step / 4, step / 4);
        }
    }

    // --------------------------------------------------------------- colors
    bool darkBg = brightness(theme.bg) < 0.5;
    if (options.recolor) {
        result.colors.push_back({channels::BG, theme.bg, false, 1.f});
        result.colors.push_back({channels::Ground, theme.ground, false, 1.f});
        result.colors.push_back({channels::Ground2, theme.ground2, false, 1.f});
        result.colors.push_back({channels::Line, theme.line, true, 1.f});
        result.colors.push_back({channels::Middle, theme.middle, false, 1.f});
        result.colors.push_back({channels::Middle2, theme.middle2, false, 1.f});
        result.colors.push_back({channels::Obj, theme.outline, false, 1.f});
        result.colors.push_back({channels::Line3D, darker(theme.outline, 0.6), false, 1.f});
        result.colors.push_back({channels::Blocks, theme.outline, false, 1.f});
        result.colors.push_back({channels::Spikes, theme.spike, false, 1.f});
    }
    result.colors.push_back({channels::Glow, theme.glow, true, 0.9f});
    result.colors.push_back({channels::SurfaceDeco, theme.deco, false, 1.f});
    result.colors.push_back({channels::AirDeco, theme.air, darkBg, theme.airOpacity});
    result.colors.push_back({channels::BackDeco, theme.back, darkBg, theme.backOpacity});
    result.colors.push_back({channels::Accent, theme.glow, true, 1.f});

    return result;
}

} // namespace lad
