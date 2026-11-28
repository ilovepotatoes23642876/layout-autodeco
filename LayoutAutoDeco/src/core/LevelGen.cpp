#include "LevelGen.hpp"
#include "Rng.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace lad {

// ---------------------------------------------------------------------------
// Tables
// ---------------------------------------------------------------------------

char const* gameModeName(GameMode mode) {
    switch (mode) {
        case GameMode::Cube: return "Cube";
        case GameMode::Ship: return "Ship";
        case GameMode::Ball: return "Ball";
        case GameMode::Ufo: return "UFO";
        case GameMode::Wave: return "Wave";
        case GameMode::Robot: return "Robot";
        case GameMode::Spider: return "Spider";
        case GameMode::Swing: return "Swing";
        case GameMode::Mixed: return "Mixed";
    }
    return "Cube";
}

char const* difficultyName(Difficulty difficulty) {
    switch (difficulty) {
        case Difficulty::Easy: return "Easy";
        case Difficulty::Normal: return "Normal";
        case Difficulty::Hard: return "Hard";
        case Difficulty::Harder: return "Harder";
        case Difficulty::Insane: return "Insane";
        case Difficulty::Demon: return "Demon";
    }
    return "Normal";
}

static constexpr double kLengthSeconds[kLengthCount] = {9.0, 22.0, 45.0, 80.0, 130.0};
static char const* const kLengthNames[kLengthCount] = {
    "Tiny (~9s)", "Short (~22s)", "Medium (~45s)", "Long (~80s)", "XL (~130s)"
};

// Player speed in units per second for 0.5x, 1x, 2x, 3x, 4x.
static constexpr double kSpeedUnits[kSpeedCount] = {251.16, 311.58, 387.42, 468.0, 576.0};
static char const* const kSpeedNames[kSpeedCount] = {"0.5x", "1x", "2x", "3x", "4x"};
static constexpr int kSpeedPortals[kSpeedCount] = {
    ids::SpeedSlow, ids::SpeedNormal, ids::SpeedFast, ids::SpeedFaster, ids::SpeedFastest
};

char const* lengthName(int length) {
    return kLengthNames[std::clamp(length, 0, kLengthCount - 1)];
}
char const* speedName(int speed) {
    return kSpeedNames[std::clamp(speed, 0, kSpeedCount - 1)];
}
double lengthSeconds(int length) {
    return kLengthSeconds[std::clamp(length, 0, kLengthCount - 1)];
}
double speedUnitsPerSecond(int speed) {
    return kSpeedUnits[std::clamp(speed, 0, kSpeedCount - 1)];
}

namespace {

// Per-difficulty tuning. Distances are in blocks at 1x speed and get scaled
// by the speed factor where it matters.
struct Tuning {
    // cube / robot
    double cubeGapSec;   // average time between obstacles
    int cubeMaxSpikes;   // longest spike row (also capped by physics)
    int wCubeSpikes, wCubeHop, wCubePlatform, wCubePit, wCubeStairs, wCubeOrb, wRobotWall;
    // ship / swing
    int shipHeight;      // free rows in the tunnel
    int shipStepEvery;   // columns per 1-row change of the tunnel
    double shipSpikeChance;
    // ufo
    int ufoGap;
    int ufoSpacing;
    int ufoMaxDelta;
    // wave
    int waveHeight;
    int waveSegMin, waveSegMax;
    // ball
    int ballHeight;
    int ballSpacing;
    int ballMaxGroup;
    // spider
    int spiderSpacing;
};

constexpr Tuning kTuning[kDifficultyCount] = {
    // Easy
    {1.30, 1, 40, 20, 25, 0, 15, 0, 8,
     6, 4, 0.00,
     5, 10, 1,
     5, 4, 8,
     5, 9, 1,
     7},
    // Normal
    {1.05, 2, 30, 15, 22, 15, 13, 5, 10,
     5, 3, 0.10,
     4, 9, 2,
     4, 3, 7,
     5, 7, 2,
     5},
    // Hard
    {0.88, 2, 26, 12, 20, 18, 12, 12, 12,
     4, 2, 0.18,
     4, 8, 2,
     4, 3, 6,
     4, 6, 2,
     4},
    // Harder
    {0.76, 3, 24, 10, 18, 20, 12, 16, 14,
     4, 2, 0.25,
     3, 7, 3,
     3, 2, 5,
     4, 5, 3,
     3},
    // Insane
    {0.64, 3, 22, 10, 16, 20, 12, 20, 15,
     3, 1, 0.0,
     3, 6, 3,
     3, 2, 4,
     4, 5, 3,
     3},
    // Demon
    {0.54, 3, 20, 10, 15, 20, 12, 23, 15,
     3, 1, 0.0,
     3, 5, 4,
     2, 1, 3,
     3, 4, 3,
     2},
};

constexpr int kRows = 10;          // the flying area is 10 blocks tall
constexpr double kPortalY = 45.0;  // portals cover rows 0..2
constexpr double kSpeedPortalY = 30.0;

struct Ctx {
    GenOptions opt;
    Rng rng;
    int baseCol = 0;   // absolute grid column of local column 0
    double bps = 0.0;  // blocks per second
    double sf = 1.0;   // speed factor relative to 1x
    int d = 1;         // difficulty index
    Tuning const* t = nullptr;
    std::vector<GDObject> objects;
    std::set<std::pair<int, int>> used; // local (col, row) cells with gameplay objects

    explicit Ctx(GenOptions const& o) : opt(o), rng(o.seed) {}

    bool isUsed(int col, int row) const { return used.count({col, row}) != 0; }

    void block(int col, int row) {
        if (row < 0 || row >= 40 || isUsed(col, row)) return;
        used.insert({col, row});
        GDObject o;
        o.id = ids::Block;
        o.x = cellX(baseCol + col);
        o.y = cellY(row);
        o.mainColor = channels::Blocks;
        o.groups = {kLayoutGroup};
        objects.push_back(std::move(o));
    }

    void fill(int col, int rowFrom, int rowTo) {
        for (int r = rowFrom; r <= rowTo; r++) block(col, r);
    }

    void spike(int col, int row, bool down = false) {
        if (row < 0 || isUsed(col, row)) return;
        used.insert({col, row});
        GDObject o;
        o.id = ids::Spike;
        o.x = cellX(baseCol + col);
        o.y = cellY(row);
        o.rotation = down ? 180.0 : 0.0;
        o.mainColor = channels::Spikes;
        o.groups = {kLayoutGroup};
        objects.push_back(std::move(o));
    }

    void orb(int col, int row) {
        if (isUsed(col, row)) return;
        used.insert({col, row});
        GDObject o;
        o.id = ids::YellowOrb;
        o.x = cellX(baseCol + col);
        o.y = cellY(row);
        o.groups = {kLayoutGroup};
        objects.push_back(std::move(o));
    }

    void portal(int id, int col, double y) {
        GDObject o;
        o.id = id;
        o.x = cellX(baseCol + col);
        o.y = y;
        o.groups = {kLayoutGroup};
        objects.push_back(std::move(o));
    }

    int scaled(double blocks) const {
        return static_cast<int>(std::ceil(blocks * sf - 1e-9));
    }
};

int portalFor(GameMode mode) {
    switch (mode) {
        case GameMode::Cube: return ids::CubePortal;
        case GameMode::Ship: return ids::ShipPortal;
        case GameMode::Ball: return ids::BallPortal;
        case GameMode::Ufo: return ids::UfoPortal;
        case GameMode::Wave: return ids::WavePortal;
        case GameMode::Robot: return ids::RobotPortal;
        case GameMode::Spider: return ids::SpiderPortal;
        case GameMode::Swing: return ids::SwingPortal;
        case GameMode::Mixed: return ids::CubePortal;
    }
    return ids::CubePortal;
}

// ---------------------------------------------------------------------------
// Cube & robot
// ---------------------------------------------------------------------------
//
// Rough cube physics (normal gravity, normal size): a jump peaks a bit over
// 2 blocks high and lands about 4.3 blocks later at 1x. The part of the jump
// that clears a spike's hitbox is about 110 units at 1x, which is why a
// triple spike is the limit at 1x and a double at 0.5x.

int cubeSpikeLimit(Ctx const& c) {
    double span = 110.0 * c.sf * 0.92; // keep a safety margin
    int n = static_cast<int>(std::floor((span - 36.0) / 30.0)) + 1;
    return std::clamp(n, 1, 3);
}

void genCubeLike(Ctx& c, int start, int len, bool robot) {
    Tuning const& t = *c.t;
    int end = start + len;
    double jumpLen = 4.3 * c.sf;
    int minGap = static_cast<int>(std::ceil(jumpLen)) + 1;
    int maxSpikes = std::min(t.cubeMaxSpikes, cubeSpikeLimit(c));
    int runOut = minGap + 2;

    int pos = start + std::max(4, c.scaled(4.0));

    enum Pattern { Spikes, Hop, Platform, Pit, Stairs, Orb, Wall, PatternCount };
    std::vector<int> weights = {
        t.wCubeSpikes, t.wCubeHop, t.wCubePlatform, t.wCubePit,
        t.wCubeStairs, t.wCubeOrb, robot ? t.wRobotWall : 0
    };

    int guard = 0;
    while (guard++ < 10000) {
        int room = end - runOut - pos;
        if (room < 2) break;

        int pattern = c.rng.weighted(weights);
        int width = 0;
        int extraGap = 0;

        switch (pattern) {
            case Spikes: {
                int n = std::min(c.rng.range(1, maxSpikes), room);
                for (int i = 0; i < n; i++) c.spike(pos + i, 0);
                width = n;
                break;
            }
            case Hop: {
                bool tall = robot && c.rng.chance(0.4);
                bool spikeAfter = c.d >= 1 && room >= 2 && c.rng.chance(0.5);
                c.fill(pos, 0, tall ? 1 : 0);
                if (spikeAfter) c.spike(pos + 1, 0);
                width = spikeAfter ? 2 : 1;
                break;
            }
            case Platform: {
                int length = std::min(c.rng.range(3, 7), room);
                if (length < 3) { width = 0; break; }
                int height = (robot && c.rng.chance(0.35)) ? 2 : 1;
                for (int i = 0; i < length; i++) c.fill(pos + i, 0, height - 1);
                if (c.d >= 1 && length >= 5 && c.rng.chance(0.6)) {
                    int m = c.rng.range(1, std::min(maxSpikes, length - 3));
                    int s = pos + c.rng.range(2, length - 1 - m);
                    for (int i = 0; i < m; i++) c.spike(s + i, height);
                }
                width = length;
                break;
            }
            case Pit: {
                int a = c.rng.range(2, 3);
                int p = c.rng.range(1, maxSpikes);
                int b = c.rng.range(2, 4);
                if (a + p + b > room) { width = 0; break; }
                for (int i = 0; i < a; i++) c.block(pos + i, 0);
                for (int i = 0; i < p; i++) c.spike(pos + a + i, 0);
                for (int i = 0; i < b; i++) c.block(pos + a + p + i, 0);
                width = a + p + b;
                break;
            }
            case Stairs: {
                int steps = c.d == 0 ? 2 : c.rng.range(2, 3);
                int stepWidth = c.sf > 1.3 ? 3 : c.rng.range(2, 3);
                if (steps * stepWidth > room) { width = 0; break; }
                for (int k = 1; k <= steps; k++) {
                    for (int i = 0; i < stepWidth; i++) {
                        c.fill(pos + (k - 1) * stepWidth + i, 0, k - 1);
                    }
                }
                // a spike guarding the end of the top step on harder levels
                if (c.d >= 3 && stepWidth == 3 && c.rng.chance(0.4)) {
                    c.spike(pos + steps * stepWidth - 1, steps);
                }
                width = steps * stepWidth;
                extraGap = c.scaled(2.5);
                break;
            }
            case Orb: {
                // A pit too long to jump, with a yellow orb near the top of
                // the jump. Missing the orb means landing in the pit.
                int p = std::clamp(static_cast<int>(std::lround(5.0 * c.sf)), 4, 8);
                if (p > room) { width = 0; break; }
                for (int i = 0; i < p; i++) c.spike(pos + i, 0);
                int orbCol = pos + std::max(1, static_cast<int>(std::floor(2.15 * c.sf)));
                c.orb(orbCol, 2);
                width = p;
                extraGap = c.scaled(2.5);
                break;
            }
            case Wall: {
                // robot only: a 2-high wall you have to hold-jump over
                int w = c.rng.range(1, 2);
                if (w > room) { width = 0; break; }
                for (int i = 0; i < w; i++) c.fill(pos + i, 0, 1);
                width = w;
                extraGap = 1;
                break;
            }
            default: break;
        }

        if (width == 0) {
            // pattern didn't fit, try a single spike or stop
            if (room >= 1 && c.rng.chance(0.5)) {
                c.spike(pos, 0);
                width = 1;
            } else {
                break;
            }
        }

        int gap = static_cast<int>(std::lround(t.cubeGapSec * c.bps * c.rng.realRange(0.8, 1.25)));
        pos += width + std::max(minGap, gap) + extraGap;
    }
}

// ---------------------------------------------------------------------------
// Tunnels (ship, swing, wave)
// ---------------------------------------------------------------------------

struct Column {
    int floor = 0;  // number of solid rows from the bottom (0 = the ground)
    int height = 3; // free rows above the floor
};

void buildTunnel(Ctx& c, int start, std::vector<Column> const& cols, double spikeChance) {
    int lastSpike = -100;
    for (size_t i = 0; i < cols.size(); i++) {
        int col = start + static_cast<int>(i);
        Column const& k = cols[i];
        int ceiling = k.floor + k.height;
        if (k.floor > 0) c.fill(col, 0, k.floor - 1);
        if (ceiling < kRows) c.fill(col, ceiling, kRows - 1);

        // spikes only on flat stretches with enough room, away from the ends
        if (spikeChance <= 0.0) continue;
        if (i < 6 || i + 6 >= cols.size()) continue;
        Column const& prev = cols[i - 1];
        Column const& next = cols[i + 1];
        bool flat = prev.floor == k.floor && next.floor == k.floor &&
                    prev.height == k.height && next.height == k.height;
        if (!flat || k.height < 4) continue;
        if (col - lastSpike < 3) continue;
        if (!c.rng.chance(spikeChance)) continue;
        bool onCeiling = (ceiling < kRows) && c.rng.chance(0.5);
        if (onCeiling) c.spike(col, ceiling - 1, true);
        else c.spike(col, k.floor, false);
        lastSpike = col;
    }
}

// Random-walk tunnel used by ship and swing.
void genFlyTunnel(Ctx& c, int start, int len, int height, int stepEvery, double spikeChance) {
    height = std::clamp(height, 3, 8);
    int maxFloor = kRows - height;
    int lead = std::max(4, c.scaled(5.0));
    int homeHeight = std::min(height, 3);

    std::vector<Column> cols(static_cast<size_t>(std::max(len - 1, 0)));
    int floor = 0;
    int h = height;
    int target = 0;
    int sinceChange = 0;
    int hold = 0;

    for (size_t i = 0; i < cols.size(); i++) {
        int remaining = static_cast<int>(cols.size() - i);
        int needed = floor * stepEvery + (h - homeHeight) * stepEvery + 5;
        sinceChange++;

        if (static_cast<int>(i) < lead) {
            floor = 0;
        } else if (remaining <= needed) {
            // head home: floor to the ground, then squeeze down to 3 rows so
            // the player lines up with the next portal
            if (sinceChange >= stepEvery) {
                if (floor > 0) { floor--; sinceChange = 0; }
                else if (h > homeHeight) { h--; sinceChange = 0; }
            }
        } else {
            if (floor == target) {
                if (hold > 0) {
                    hold--;
                } else {
                    int tries = 0;
                    do {
                        target = c.rng.range(0, maxFloor);
                    } while (std::abs(target - floor) < 2 && tries++ < 6 && maxFloor >= 2);
                    hold = c.rng.range(0, 3 * stepEvery);
                }
            } else if (sinceChange >= stepEvery) {
                floor += (target > floor) ? 1 : -1;
                sinceChange = 0;
            }
        }
        cols[i] = Column{floor, h};
    }
    buildTunnel(c, start + 1, cols, spikeChance);
}

void genWave(Ctx& c, int start, int len) {
    Tuning const& t = *c.t;
    int height = std::clamp(t.waveHeight, 2, 6);
    int maxFloor = kRows - height;
    int segMin = std::max(1, c.scaled(t.waveSegMin));
    int segMax = std::max(segMin, c.scaled(t.waveSegMax));
    int lead = std::max(4, c.scaled(4.0));

    std::vector<Column> cols(static_cast<size_t>(std::max(len - 1, 0)));
    int floor = 0;
    int h = height;
    int dir = 1;
    int seg = c.rng.range(segMin, segMax);
    int homeHeight = std::min(height, 3);

    for (size_t i = 0; i < cols.size(); i++) {
        int remaining = static_cast<int>(cols.size() - i);
        if (static_cast<int>(i) < lead) {
            floor = 0;
        } else if (remaining <= floor + (h - homeHeight) + 5) {
            // go down to the ground, then lower the ceiling to funnel
            if (floor > 0) floor--;
            else if (h > homeHeight) h--;
        } else {
            if (seg <= 0 || floor + dir < 0 || floor + dir > maxFloor) {
                dir = -dir;
                seg = c.rng.range(segMin, segMax);
            }
            if (floor + dir >= 0 && floor + dir <= maxFloor) floor += dir;
            seg--;
        }
        cols[i] = Column{floor, h};
    }
    buildTunnel(c, start + 1, cols, 0.0);
}

// ---------------------------------------------------------------------------
// Ball & spider: floor + ceiling, spikes on alternating sides
// ---------------------------------------------------------------------------

void genBallLike(Ctx& c, int start, int len, bool spider) {
    Tuning const& t = *c.t;
    int end = start + len;
    int height = spider ? 5 : std::clamp(t.ballHeight, 3, 6);
    int spacingBase = spider ? t.spiderSpacing : t.ballSpacing;
    int spacing = std::max(spider ? 2 : 3,
        static_cast<int>(std::lround(spacingBase * c.sf * (spider ? 1.0 : height / 4.0))));
    int maxGroup = spider ? std::min(3, t.ballMaxGroup + 1) : t.ballMaxGroup;

    // ceiling
    for (int col = start + 1; col < end; col++) c.fill(col, height, height + 1);

    int stripLen = 5;
    int stripStart = end - stripLen - 1;
    int pos = start + std::max(6, c.scaled(6.0));
    bool onFloor = true; // first group goes on the floor
    int lastEnd = pos;

    int guard = 0;
    while (guard++ < 10000) {
        int n = c.rng.range(1, maxGroup);
        if (pos + n + spacing > stripStart) break;
        for (int i = 0; i < n; i++) {
            if (onFloor) c.spike(pos + i, 0, false);
            else c.spike(pos + i, height - 1, true);
        }
        lastEnd = pos + n;
        pos += n + static_cast<int>(std::lround(spacing * c.rng.realRange(1.0, 1.4)));
        if (c.rng.chance(0.65)) onFloor = !onFloor;
    }

    // ceiling spike strip at the end keeps the player on the floor so they
    // line up with the next portal
    if (stripStart - lastEnd >= spacing) {
        for (int i = 0; i < stripLen; i++) c.spike(stripStart + i, height - 1, true);
    }
}

// ---------------------------------------------------------------------------
// UFO: gates with a gap
// ---------------------------------------------------------------------------

void genUfo(Ctx& c, int start, int len) {
    Tuning const& t = *c.t;
    int end = start + len;
    int gap = std::clamp(t.ufoGap, 3, 6);
    int spacing = std::max(4, static_cast<int>(std::lround(t.ufoSpacing * c.sf)));
    int maxDelta = t.ufoMaxDelta;
    int funnel = 5;

    int pos = start + std::max(6, c.scaled(6.0));
    int bottom = 1;

    int guard = 0;
    while (guard++ < 10000) {
        if (pos + 2 + funnel + 2 > end) break;
        bool last = pos + spacing + 2 + funnel + 2 > end;

        int next = std::clamp(bottom + c.rng.range(-maxDelta, maxDelta), 0, kRows - gap);
        if (last) next = std::min(next, 1);
        for (int i = 0; i < 2; i++) {
            if (next > 0) c.fill(pos + i, 0, next - 1);
            c.fill(pos + i, next + gap, kRows - 1);
        }
        // on harder levels, spikes on the ground between gates
        if (!last && c.d >= 3 && spacing >= 6 && c.rng.chance(0.5)) {
            for (int col = pos + 3; col <= pos + spacing - 2; col++) c.spike(col, 0);
        }
        bottom = next;
        pos += spacing;
    }

    // funnel: low ceiling right before the next portal
    for (int col = end - funnel - 1; col < end - 1; col++) c.fill(col, 3, kRows - 1);
}

// ---------------------------------------------------------------------------
// Sections
// ---------------------------------------------------------------------------

void genSection(Ctx& c, GameMode mode, int start, int len) {
    Tuning const& t = *c.t;
    c.portal(portalFor(mode), start, kPortalY);
    switch (mode) {
        case GameMode::Cube: genCubeLike(c, start, len, false); break;
        case GameMode::Robot: genCubeLike(c, start, len, true); break;
        case GameMode::Ship:
            genFlyTunnel(c, start, len, t.shipHeight,
                std::max(1, c.scaled(t.shipStepEvery)), t.shipSpikeChance);
            break;
        case GameMode::Swing:
            genFlyTunnel(c, start, len, t.shipHeight + 1,
                std::max(1, c.scaled(t.shipStepEvery + 1)), t.shipSpikeChance * 0.5);
            break;
        case GameMode::Wave: genWave(c, start, len); break;
        case GameMode::Ball: genBallLike(c, start, len, false); break;
        case GameMode::Spider: genBallLike(c, start, len, true); break;
        case GameMode::Ufo: genUfo(c, start, len); break;
        case GameMode::Mixed: genCubeLike(c, start, len, false); break;
    }
}

GameMode pickMixedMode(Rng& rng, GameMode previous) {
    static const GameMode modes[] = {
        GameMode::Cube, GameMode::Ship, GameMode::Ball, GameMode::Ufo,
        GameMode::Wave, GameMode::Robot, GameMode::Spider, GameMode::Swing
    };
    std::vector<int> weights = {3, 3, 2, 2, 2, 2, 1, 1};
    for (size_t i = 0; i < weights.size(); i++) {
        if (modes[i] == previous) weights[i] = 0;
    }
    int idx = rng.weighted(weights);
    return modes[idx < 0 ? 0 : idx];
}

} // namespace

GenResult generateLayout(GenOptions const& options) {
    Ctx c(options);
    c.d = std::clamp(static_cast<int>(options.difficulty), 0, kDifficultyCount - 1);
    c.t = &kTuning[c.d];
    int speed = std::clamp(options.speed, 0, kSpeedCount - 1);
    c.bps = kSpeedUnits[speed] / kBlock;
    c.sf = kSpeedUnits[speed] / kSpeedUnits[1];

    // Where to start: right after the existing level (with a little space),
    // or at the very start of an empty level.
    if (options.startX > 1.0) {
        c.baseCol = static_cast<int>(std::ceil(options.startX / kBlock)) + 4;
    } else {
        c.baseCol = 0;
    }

    int totalCols = std::max(30, static_cast<int>(std::lround(lengthSeconds(options.length) * c.bps)));

    GenResult result;
    result.startX = cellX(c.baseCol);

    // speed portal right at the start
    c.portal(kSpeedPortals[speed], 1, kSpeedPortalY);
    int pos = 3;

    if (options.mode != GameMode::Mixed) {
        genSection(c, options.mode, pos, totalCols);
        result.sections.push_back(options.mode);
        pos += totalCols;
    } else {
        int remaining = totalCols;
        GameMode previous = GameMode::Mixed;
        bool first = true;
        while (remaining > 0) {
            int len = static_cast<int>(std::lround(c.rng.realRange(8.0, 12.0) * c.bps));
            if (remaining - len < static_cast<int>(6.0 * c.bps)) len = remaining;
            GameMode mode = first ? GameMode::Cube : pickMixedMode(c.rng, previous);
            genSection(c, mode, pos, len);
            result.sections.push_back(mode);
            pos += len;
            remaining -= len;
            previous = mode;
            first = false;
        }
    }

    result.endX = cellX(c.baseCol + pos + 8);
    result.seconds = (pos * kBlock) / kSpeedUnits[speed];
    result.objects = std::move(c.objects);
    return result;
}

} // namespace lad
