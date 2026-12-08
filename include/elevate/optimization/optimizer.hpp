// Search for cost function weights.
//
// Protocol (docs/BENCHMARK_PROTOCOL.md): candidates are ranked on training
// seeds, the finalists are chosen on separate validation seeds, and the reported
// numbers come from test seeds that influenced no decision.
#pragma once

#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

#include "elevate/analytics/benchmark.hpp"

namespace elevate {

struct OptimizerSpec {
    AlgorithmId algorithm = AlgorithmId::Cost;
    std::vector<ScenarioId> scenarios{ScenarioId::Normal, ScenarioId::Low, ScenarioId::Lunch};
    int randomCandidates = 40;
    int coordinateRounds = 2;
    int finalists = 5;
    Tick ticks = 5000;
    std::uint64_t trainSeed = 1000;
    std::uint64_t validationSeed = 2000;
    std::uint64_t testSeed = 4000;
    int trainRuns = 6;
    int validationRuns = 10;
    int testRuns = 30;
    std::uint64_t searchSeed = 1;
    unsigned threads = 0;
};

// Lower is better. `candidate` and `baseline` are matched by (scenario, seed).
// Completing fewer trips than the baseline is heavily penalised, so a low mean
// wait cannot be bought by serving fewer people; pending waits are included.
double objective(const std::vector<RunResult>& candidate, const std::vector<RunResult>& baseline);

struct Candidate {
    CostWeights weights;
    std::string origin;  // default, random, coordinate
    double train = 0;
    double validation = -1;  // -1: not a finalist
};

struct OptimizationResult {
    std::vector<Candidate> candidates;
    std::size_t best = 0;  // chosen on validation seeds
    double defaultTest = 0;
    double bestTest = 0;
    std::vector<RunResult> testBaseline;
    std::vector<RunResult> testDefault;
    std::vector<RunResult> testBest;
};

OptimizationResult optimizeWeights(const OptimizerSpec& spec,
                                   const std::function<void(const std::string&)>& log = nullptr);

void writeCandidatesCsv(std::ostream& out, const OptimizationResult& result);

}  // namespace elevate
