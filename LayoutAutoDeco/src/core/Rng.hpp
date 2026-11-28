#pragma once

// Small deterministic RNG (splitmix64). We don't use <random> distributions
// because their output differs between standard libraries, and we want the
// same seed to give the same level everywhere.

#include <cstdint>
#include <string_view>
#include <vector>

namespace lad {

class Rng {
public:
    explicit Rng(uint64_t seed) : m_state(seed ? seed : 0x9E3779B97F4A7C15ull) {}

    uint64_t next() {
        uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    // inclusive range [lo, hi]
    int range(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + static_cast<int>(next() % static_cast<uint64_t>(hi - lo + 1));
    }

    // [0, 1)
    double real() {
        return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
    }

    double realRange(double lo, double hi) {
        return lo + (hi - lo) * real();
    }

    bool chance(double p) {
        return real() < p;
    }

    template <class T>
    T const& pick(std::vector<T> const& v) {
        return v[static_cast<size_t>(range(0, static_cast<int>(v.size()) - 1))];
    }

    // Picks an index using integer weights. Returns -1 if all weights are 0.
    int weighted(std::vector<int> const& weights) {
        int total = 0;
        for (int w : weights) total += (w > 0 ? w : 0);
        if (total <= 0) return -1;
        int roll = range(0, total - 1);
        for (size_t i = 0; i < weights.size(); i++) {
            int w = weights[i] > 0 ? weights[i] : 0;
            if (roll < w) return static_cast<int>(i);
            roll -= w;
        }
        return static_cast<int>(weights.size()) - 1;
    }

private:
    uint64_t m_state;
};

// FNV-1a, used to turn seed text / theme text into numbers.
inline uint64_t hashString(std::string_view text) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (unsigned char c : text) {
        h ^= c;
        h *= 0x100000001b3ull;
    }
    return h;
}

} // namespace lad
