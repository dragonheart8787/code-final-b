// Headless batch experiments with paired comparisons: every algorithm sees the
// same external demand for a given (scenario, seed).
#pragma once

#include <functional>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

#include "elevate/analytics/metrics.hpp"

namespace elevate {

struct BenchmarkSpec {
    std::vector<AlgorithmId> algorithms;
    std::vector<ScenarioId> scenarios;
    std::uint64_t firstSeed = 3000;
    int runs = 30;
    Tick ticks = 10000;
    Tick drainLimit = 0;  // > 0: stop arrivals afterwards and clear remaining requests
    std::vector<std::pair<std::string, std::string>> overrides;  // config key, value
    unsigned threads = 0;  // 0 = hardware concurrency
    std::string commit;    // recorded in the output
};

struct RunResult {
    ScenarioId scenario = ScenarioId::Normal;
    AlgorithmId algorithm = AlgorithmId::Teacher;
    std::uint64_t seed = 0;
    Metrics metrics;
    Tick drainTicks = 0;
    bool drained = false;
};

// Throws std::invalid_argument for unknown override keys or invalid values.
SimulationConfig benchmarkConfig(const BenchmarkSpec& spec, ScenarioId scenario,
                                 AlgorithmId algorithm, std::uint64_t seed);
RunResult runOne(const SimulationConfig& config, Tick ticks, Tick drainLimit);
// Results are ordered by scenario, algorithm, seed whatever the thread count.
std::vector<RunResult> runBenchmark(const BenchmarkSpec& spec,
                                    const std::function<void(int, int)>& progress = nullptr);

struct Summary {
    int n = 0;
    double mean = 0;
    double sd = 0;
    double min = 0;
    double p25 = 0;
    double median = 0;
    double p75 = 0;
    double max = 0;
    double ciLow = 0;   // 95 % confidence interval of the mean (Student t)
    double ciHigh = 0;
};
Summary summarize(std::vector<double> values);

struct Comparison {
    ScenarioId scenario;
    AlgorithmId algorithm;
    std::string metric;
    bool lowerIsBetter = true;
    double baselineMean = 0;
    double mean = 0;
    double improvementPercent = 0;  // positive = better than the Teacher Baseline
    Summary pairedDifference;       // (algorithm - baseline) per seed
    int wins = 0;                   // seeds on which the algorithm is strictly better
};
// Empty when the benchmark did not include the Teacher Baseline.
std::vector<Comparison> compareWithBaseline(const std::vector<RunResult>& results);

void writeRunsCsv(std::ostream& out, const BenchmarkSpec& spec,
                  const std::vector<RunResult>& results);
void writeSummaryCsv(std::ostream& out, const std::vector<RunResult>& results);
void writeComparisonCsv(std::ostream& out, const std::vector<Comparison>& comparisons);
void writeBenchmarkJson(std::ostream& out, const BenchmarkSpec& spec,
                        const std::vector<RunResult>& results);

}  // namespace elevate
