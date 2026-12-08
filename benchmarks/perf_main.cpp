// Engine speed measurement (not part of the tests): ticks per second for every
// algorithm with and without per tick invariant validation.
//   elevate_perf [ticks]
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "elevate/simulation/simulation.hpp"

int main(int argc, char** argv) {
    using namespace elevate;
    const long long ticks = argc > 1 ? std::atoll(argv[1]) : 200000;
    if (ticks <= 0) {
        std::fprintf(stderr, "usage: elevate_perf [ticks]\n");
        return 2;
    }
    std::printf("Overload scenario, %lld ticks per measurement\n", ticks);
    std::printf("%-11s %16s %16s\n", "algorithm", "validated t/s", "unvalidated t/s");
    for (int a = 0; a < kAlgorithmCount; ++a) {
        double rate[2] = {};
        std::uint64_t hash[2] = {};
        for (int mode = 0; mode < 2; ++mode) {
            Simulation sim(scenarioConfig(ScenarioId::Overload, static_cast<AlgorithmId>(a), 1));
            sim.setValidation(mode == 0);
            const auto start = std::chrono::steady_clock::now();
            sim.run(ticks);
            const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
            rate[mode] = static_cast<double>(ticks) / elapsed.count();
            hash[mode] = sim.stateHash();
        }
        std::printf("%-11s %16.0f %16.0f%s\n", algorithmKey(static_cast<AlgorithmId>(a)), rate[0],
                    rate[1], hash[0] == hash[1] ? "" : "  STATE MISMATCH");
    }
    return 0;
}
