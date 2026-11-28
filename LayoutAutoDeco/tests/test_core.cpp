// Offline tests for the layout generator, theme parser and auto deco.
// Build (from the project folder):
//   g++ -std=c++20 -O2 -Isrc tests/test_core.cpp src/core/*.cpp -o test_core

#include "core/AutoDeco.hpp"
#include "core/LevelGen.hpp"
#include "core/Theme.hpp"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace lad;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, ...)                                     \
    do {                                                     \
        g_checks++;                                          \
        if (!(cond)) {                                       \
            g_failures++;                                    \
            if (g_failures <= 40) {                          \
                std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                std::printf(__VA_ARGS__);                    \
                std::printf("\n");                           \
            }                                                \
        }                                                    \
    } while (0)

struct Cells {
    std::set<std::pair<int, int>> solid, hazard, orb;
    std::map<int, int> portalAt; // col -> portal id
    int minCol = 1 << 30, maxCol = -(1 << 30);
};

static int colOf(double x) { return static_cast<int>(std::floor(x / 30.0)); }
static int rowOf(double y) { return static_cast<int>(std::floor(y / 30.0)); }

static Cells index(GenResult const& r) {
    Cells c;
    for (auto const& o : r.objects) {
        int col = colOf(o.x), row = rowOf(o.y);
        c.minCol = std::min(c.minCol, col);
        c.maxCol = std::max(c.maxCol, col);
        if (o.id == ids::Block) c.solid.insert({col, row});
        else if (o.id == ids::Spike) c.hazard.insert({col, row});
        else if (o.id == ids::YellowOrb) c.orb.insert({col, row});
        else c.portalAt[col] = o.id;
    }
    return c;
}

static bool blocked(Cells const& c, int col, int row) {
    if (row < 0 || row > 9) return true;
    return c.solid.count({col, row}) || c.hazard.count({col, row});
}

// Breadth-first reachability through a section for flying modes.
// moveUp/moveDown = max rows per column. slideOnly: wave-style (must move
// diagonally unless touching a surface).
static bool reachable(Cells const& c, int fromCol, int toCol, int up, int down, bool wave) {
    std::set<int> rows = {0, 1, 2};
    for (int col = fromCol; col < toCol; col++) {
        std::set<int> next;
        for (int r : rows) {
            for (int d = -down; d <= up; d++) {
                int nr = r + d;
                if (blocked(c, col + 1, nr)) continue;
                if (wave && d == 0) {
                    // wave can only go straight while sliding on a surface
                    bool onSurface = blocked(c, col + 1, nr - 1) || blocked(c, col + 1, nr + 1) || nr == 0;
                    if (!onSurface) continue;
                }
                // no corner cutting
                if (d != 0 && blocked(c, col, nr) && blocked(c, col + 1, r)) continue;
                next.insert(nr);
            }
        }
        if (next.empty()) return false;
        rows = next;
    }
    return true;
}

static void testLayouts() {
    int generated = 0;
    long long totalObjects = 0;
    size_t maxObjects = 0;
    for (int mode = 0; mode < kGameModeCount; mode++) {
        for (int diff = 0; diff < kDifficultyCount; diff++) {
            for (int speed = 0; speed < kSpeedCount; speed++) {
                for (int length = 0; length < kLengthCount; length += 2) {
                    for (uint64_t seed = 1; seed <= 6; seed++) {
                        GenOptions o;
                        o.mode = static_cast<GameMode>(mode);
                        o.difficulty = static_cast<Difficulty>(diff);
                        o.speed = speed;
                        o.length = length;
                        o.seed = seed * 7919 + mode * 31 + diff;
                        GenResult r = generateLayout(o);
                        generated++;
                        totalObjects += static_cast<long long>(r.objects.size());
                        maxObjects = std::max(maxObjects, r.objects.size());

                        char tag[96];
                        std::snprintf(tag, sizeof tag, "%s/%s/%s/len%d/seed%llu", gameModeName(o.mode),
                                      difficultyName(o.difficulty), speedName(speed), length,
                                      static_cast<unsigned long long>(o.seed));

                        CHECK(!r.objects.empty(), "%s: no objects", tag);
                        CHECK(!r.sections.empty(), "%s: no sections", tag);
                        double want = lengthSeconds(length);
                        CHECK(r.seconds > want * 0.8 && r.seconds < want * 1.35,
                              "%s: length %.1fs, wanted ~%.0fs", tag, r.seconds, want);

                        // no two gameplay objects in one cell, sane coordinates
                        std::set<std::pair<int, int>> seen;
                        for (auto const& ob : r.objects) {
                            CHECK(std::isfinite(ob.x) && std::isfinite(ob.y), "%s: bad coords", tag);
                            CHECK(ob.y >= 0 && ob.y < 330, "%s: y out of range %.1f", tag, ob.y);
                            if (ob.id == ids::Block || ob.id == ids::Spike || ob.id == ids::YellowOrb) {
                                bool fresh = seen.insert({colOf(ob.x), rowOf(ob.y)}).second;
                                CHECK(fresh, "%s: two objects in cell %d,%d", tag, colOf(ob.x), rowOf(ob.y));
                            }
                        }

                        Cells c = index(r);

                        // every mode portal must have a clear path: rows 0..2
                        // free at its column
                        std::vector<int> portalCols;
                        for (auto [col, id] : c.portalAt) {
                            if (id >= 200 && id <= 203) continue;
                            if (id == ids::SpeedFastest) continue;
                            portalCols.push_back(col);
                            for (int row = 0; row <= 2; row++) {
                                CHECK(!blocked(c, col, row), "%s: portal column %d blocked at row %d", tag, col, row);
                            }
                        }
                        CHECK(portalCols.size() == r.sections.size(), "%s: %zu portals for %zu sections", tag,
                              portalCols.size(), r.sections.size());

                        // per-section checks
                        for (size_t s = 0; s < r.sections.size() && s < portalCols.size(); s++) {
                            int from = portalCols[s];
                            int to = (s + 1 < portalCols.size()) ? portalCols[s + 1] : c.maxCol + 1;
                            GameMode m = r.sections[s];
                            double sf = speedUnitsPerSecond(speed) / speedUnitsPerSecond(1);

                            if (m == GameMode::Ship || m == GameMode::Swing) {
                                CHECK(reachable(c, from, to, 1, 1, false), "%s: ship section %zu blocked", tag, s);
                            }
                            if (m == GameMode::Wave) {
                                CHECK(reachable(c, from, to, 1, 1, true), "%s: wave section %zu blocked", tag, s);
                            }
                            if (m == GameMode::Ufo) {
                                CHECK(reachable(c, from, to, 2, 2, false), "%s: ufo section %zu blocked", tag, s);
                            }
                            if (m == GameMode::Cube || m == GameMode::Robot) {
                                // ground spike runs must be jumpable
                                int run = 0;
                                int longest = 0;
                                for (int col = from; col < to; col++) {
                                    bool spikeOnGround = c.hazard.count({col, 0}) != 0;
                                    bool orbAbove = false;
                                    for (int k = -8; k <= 8; k++) if (c.orb.count({col + k, 2})) orbAbove = true;
                                    if (spikeOnGround && !orbAbove) run++;
                                    else run = 0;
                                    longest = std::max(longest, run);
                                }
                                int limit = std::min(3, 1 + static_cast<int>(std::floor((110.0 * sf * 0.92 - 36.0) / 30.0)));
                                CHECK(longest <= std::max(1, limit), "%s: spike run of %d (limit %d)", tag, longest, limit);

                                // surface height: never climb more than 1 (cube) / 2 (robot) between columns
                                int maxStep = (m == GameMode::Robot) ? 2 : 1;
                                int prevTop = 0;
                                for (int col = from; col < to; col++) {
                                    int top = 0;
                                    while (c.solid.count({col, top})) top++;
                                    CHECK(top - prevTop <= maxStep, "%s: climb of %d at col %d", tag, top - prevTop, col);
                                    prevTop = top;
                                }
                            }
                            if (m == GameMode::Ball || m == GameMode::Spider) {
                                // never spikes on both floor and ceiling in the same column
                                for (int col = from; col < to; col++) {
                                    int ceilingRow = -1;
                                    for (int row = 1; row <= 9; row++) {
                                        if (c.solid.count({col, row})) { ceilingRow = row; break; }
                                    }
                                    if (ceilingRow < 0) continue;
                                    bool floorSpike = c.hazard.count({col, 0}) != 0;
                                    bool ceilSpike = c.hazard.count({col, ceilingRow - 1}) != 0;
                                    CHECK(!(floorSpike && ceilSpike), "%s: column %d has floor and ceiling spikes", tag, col);
                                }
                            }
                        }

                        // the object string must parse back to the same count
                        std::string str = toObjectsString(r.objects);
                        size_t semis = 0;
                        for (char ch : str) if (ch == ';') semis++;
                        CHECK(semis == r.objects.size(), "%s: string has %zu objects, expected %zu", tag, semis,
                              r.objects.size());
                    }
                }
            }
        }
    }
    std::printf("layouts: %d generated, avg %lld objects, max %zu\n", generated,
                totalObjects / std::max(1, generated), maxObjects);
}

static void testAppend() {
    GenOptions o;
    o.mode = GameMode::Cube;
    o.startX = 5000.0;
    GenResult r = generateLayout(o);
    double minX = 1e9;
    for (auto const& ob : r.objects) minX = std::min(minX, ob.x);
    CHECK(minX > 5000.0, "append: object at x=%.1f before startX", minX);

    GenOptions a = o, b = o;
    CHECK(toObjectsString(generateLayout(a).objects) == toObjectsString(generateLayout(b).objects),
          "same seed must give the same layout");
    b.seed = 999;
    CHECK(toObjectsString(generateLayout(a).objects) != toObjectsString(generateLayout(b).objects),
          "different seeds should differ");
}

static void testFormatting() {
    CHECK(formatNumber(15) == "15", "15 -> %s", formatNumber(15).c_str());
    CHECK(formatNumber(-15) == "-15", "-15 -> %s", formatNumber(-15).c_str());
    CHECK(formatNumber(0.5) == "0.5", "0.5 -> %s", formatNumber(0.5).c_str());
    CHECK(formatNumber(2.25) == "2.25", "2.25 -> %s", formatNumber(2.25).c_str());
    CHECK(formatNumber(1.0004) == "1", "1.0004 -> %s", formatNumber(1.0004).c_str());
    CHECK(formatNumber(-0.0001) == "0", "-0.0001 -> %s", formatNumber(-0.0001).c_str());
    GDObject o;
    o.id = 8; o.x = 45; o.y = 15; o.rotation = 180; o.mainColor = 992; o.groups = {9996};
    CHECK(toObjectString(o) == "1,8,2,45,3,15,6,180,21,992,57,9996", "obj string: %s", toObjectString(o).c_str());
}

static void testThemes() {
    struct Case { char const* text; char const* expectPrefix; };
    Case cases[] = {
        {"lava", "Lava"}, {"hell volcano", "Lava"}, {"icy cave", "Ice"}, {"Winter wonderland", "Ice"},
        {"neon city", "Neon"}, {"jungle", "Forest"}, {"outer space", "Space"}, {"galaxy", "Space"},
        {"halloween", "Spooky"}, {"candy land", "Candy"}, {"underwater", "Ocean"}, {"synthwave", "Retro"},
        {"factory", "Factory"}, {"heaven", "Sky"}, {"toxic waste", "Toxic"}, {"golden palace", "Gold"},
        {"black and white", "Monochrome"}, {"blue lava", "Lava (blue)"}, {"purple", "Custom purple"},
        {"", "Custom"}, {"asdfgh", "Custom"}, {"rainbow", "Rainbow"}, {"Stereo Madness", "Classic"},
    };
    for (auto const& tc : cases) {
        ThemeMatch m = themeFromText(tc.text);
        CHECK(m.theme.name.rfind(tc.expectPrefix, 0) == 0, "theme '%s' -> '%s', expected '%s'", tc.text,
              m.theme.name.c_str(), tc.expectPrefix);
    }
    // same text, same theme
    CHECK(themeFromText("my cool level").theme.bg.r == themeFromText("my cool level").theme.bg.r,
          "procedural themes must be stable");
    CHECK(themeFromText("lots of fire").intensityHint == 1, "intensity hint up");
    CHECK(themeFromText("minimal ice").intensityHint == -1, "intensity hint down");
    CHECK(presetNames().size() >= 12, "presets");
}

static void testDeco() {
    for (int mode = 0; mode < kGameModeCount; mode++) {
        GenOptions o;
        o.mode = static_cast<GameMode>(mode);
        o.length = 2;
        o.seed = 42 + mode;
        GenResult layout = generateLayout(o);

        std::vector<LevelObject> level;
        std::set<std::pair<int, int>> gameplayCells;
        for (auto const& ob : layout.objects) {
            LevelObject lo;
            lo.id = ob.id;
            lo.type = ob.id == ids::Block ? 0 : (ob.id == ids::Spike ? 2 : 11);
            lo.x = ob.x;
            lo.y = ob.y;
            level.push_back(lo);
            gameplayCells.insert({colOf(ob.x), rowOf(ob.y)});
        }

        for (auto theme : {"lava", "forest", "space", "spooky", "my random words"}) {
            for (int intensity = 0; intensity <= 2; intensity++) {
                DecoOptions d;
                d.intensity = intensity;
                d.seed = 7;
                ThemeMatch tm = themeFromText(theme);
                DecoResult res = autoDecorate(level, tm.theme, d);
                CHECK(res.solidCells > 0 || mode == 0, "deco: no solid cells found");
                CHECK(!res.colors.empty(), "deco: no colors");
                int overlaps = 0;
                for (auto const& ob : res.objects) {
                    CHECK(ob.groups.size() == 1 && ob.groups[0] == kDecoGroup, "deco object without deco group");
                    CHECK(ob.y >= 0, "deco below ground");
                    bool onGrid = std::fabs(ob.x - cellX(colOf(ob.x))) < 0.01 && std::fabs(ob.y - cellY(rowOf(ob.y))) < 0.01;
                    if (onGrid && ob.zLayer != zlayer::B5 && gameplayCells.count({colOf(ob.x), rowOf(ob.y)})) overlaps++;
                }
                CHECK(overlaps == 0, "deco (%s, %s, %d): %d objects on top of gameplay objects",
                      gameModeName(o.mode), theme, intensity, overlaps);
                if (mode == 1 && intensity == 1 && std::string(theme) == "lava") {
                    std::printf("deco sample (ship, lava, medium): %zu objects for %zu layout objects\n",
                                res.objects.size(), layout.objects.size());
                }
            }
        }
    }

    // previous deco must be ignored when re-decorating
    std::vector<LevelObject> level;
    LevelObject block; block.id = 1; block.type = 0; block.x = 15; block.y = 15;
    LevelObject oldDeco; oldDeco.id = 503; oldDeco.type = 7; oldDeco.x = 15; oldDeco.y = 45; oldDeco.isOurDeco = true;
    level = {block, oldDeco};
    DecoResult res = autoDecorate(level, themeFromText("neon").theme, DecoOptions{});
    bool glowAbove = false;
    for (auto const& ob : res.objects) if (ob.id == ids::GlowStraight && ob.y == 45 && ob.rotation == 0) glowAbove = true;
    CHECK(glowAbove, "glow should be placed where the old deco was");
}

int main() {
    testFormatting();
    testThemes();
    testAppend();
    testLayouts();
    testDeco();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
