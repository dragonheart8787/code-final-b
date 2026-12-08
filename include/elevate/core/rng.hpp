// Counter-based pseudo random numbers.
//
// External demand must be identical for every dispatch algorithm (fair
// comparison) and identical across compilers (reproducibility). Therefore every
// random decision is a pure function of (seed, stream, a, b): there is no shared
// generator whose state depends on the order of calls, and no std::*_distribution
// (their output is implementation defined).
#pragma once

#include <cstdint>

namespace elevate {

inline std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

inline std::uint64_t mixKey(std::uint64_t seed, std::uint64_t stream, std::uint64_t a = 0,
                            std::uint64_t b = 0) {
    std::uint64_t h = splitmix64(seed);
    h = splitmix64(h ^ (stream * 0xD1B54A32D192ED03ULL));
    h = splitmix64(h ^ a);
    return splitmix64(h ^ (b + 0x632BE59BD9B4E019ULL));
}

// Independent random streams.
namespace stream {
constexpr std::uint64_t kArrivals = 1;
constexpr std::uint64_t kPassenger = 2;
constexpr std::uint64_t kInitial = 3;
constexpr std::uint64_t kBurst = 4;
constexpr std::uint64_t kManual = 5;
constexpr std::uint64_t kFailure = 6;
constexpr std::uint64_t kDecision = 7;
}  // namespace stream

class Draw {
public:
    explicit Draw(std::uint64_t key) : state_(key) {}

    std::uint64_t next() {
        const std::uint64_t value = splitmix64(state_);
        state_ += 0x9E3779B97F4A7C15ULL;
        return value;
    }

    // Uniform integer in [lo, hi]; unbiased (rejection sampling).
    int range(int lo, int hi) {
        if (hi <= lo) return lo;
        const std::uint64_t span = static_cast<std::uint64_t>(hi - lo) + 1;
        const std::uint64_t limit = UINT64_MAX - (UINT64_MAX % span);
        std::uint64_t v = next();
        while (v >= limit) v = next();
        return lo + static_cast<int>(v % span);
    }

    bool percent(int p) { return range(1, 100) <= p; }

private:
    std::uint64_t state_;
};

}  // namespace elevate
