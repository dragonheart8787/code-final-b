#include "elevate/optimization/optimizer.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <ostream>
#include <random>
#include <stdexcept>

namespace elevate {

namespace {

constexpr int kWeightCount = 7;
const char* const kWeightKeys[kWeightCount] = {"wEta",   "wLoad",     "wDirection", "wStops",
                                               "wUsage", "wDistance", "wWaiting"};

double& weightRef(CostWeights& w, int i) {
    double* const fields[kWeightCount] = {&w.eta,   &w.load,     &w.direction, &w.stops,
                                          &w.usage, &w.distance, &w.waiting};
    return *fields[i];
}

// std::mt19937 output is standardised; the conversion is done by hand so that the
// search visits the same candidates with every standard library.
double uniform01(std::mt19937& rng) { return static_cast<double>(rng()) / 4294967296.0; }

BenchmarkSpec runsFor(const OptimizerSpec& spec, AlgorithmId algorithm, std::uint64_t firstSeed,
                      int runs, const CostWeights* weights) {
    BenchmarkSpec b;
    b.algorithms = {algorithm};
    b.scenarios = spec.scenarios;
    b.firstSeed = firstSeed;
    b.runs = runs;
    b.ticks = spec.ticks;
    b.threads = spec.threads;
    b.bothTeacherRules = false;  // the objective is normalised by the default rule
    if (weights != nullptr) {
        SimulationConfig c;
        c.weights = *weights;
        for (const char* key : kWeightKeys) b.overrides.emplace_back(key, getConfigValue(c, key));
        b.overrides.emplace_back("agingThreshold", getConfigValue(c, "agingThreshold"));
    }
    return b;
}

}  // namespace

double objective(const std::vector<RunResult>& candidate, const std::vector<RunResult>& baseline) {
    std::map<std::pair<int, std::uint64_t>, const Metrics*> reference;
    for (const RunResult& r : baseline) {
        reference[{static_cast<int>(r.scenario), r.seed}] = &r.metrics;
    }
    auto ratio = [](double a, double b) { return a / std::max(1.0, b); };
    double total = 0;
    int n = 0;
    for (const RunResult& r : candidate) {
        const auto found = reference.find({static_cast<int>(r.scenario), r.seed});
        if (found == reference.end()) continue;
        const Metrics& m = r.metrics;
        const Metrics& b = *found->second;
        const double lost =
            std::max(0.0, 1.0 - ratio(static_cast<double>(m.completedTrips),
                                      static_cast<double>(b.completedTrips)));
        total += 0.35 * ratio(m.meanWaitWithPending, b.meanWaitWithPending) +
                 0.25 * ratio(m.p95Wait, b.p95Wait) + 0.10 * ratio(m.maxWait, b.maxWait) +
                 0.20 * ratio(static_cast<double>(m.totalUsage),
                              static_cast<double>(b.totalUsage)) +
                 0.50 * m.usageImbalance + 5.0 * lost;
        ++n;
    }
    if (n == 0) throw std::invalid_argument("objective: no matching runs");
    return total / n;
}

OptimizationResult optimizeWeights(const OptimizerSpec& spec,
                                   const std::function<void(const std::string&)>& log) {
    if (spec.scenarios.empty() || spec.trainRuns < 1 || spec.validationRuns < 1 ||
        spec.testRuns < 1) {
        throw std::invalid_argument("optimizer needs scenarios and at least one run per split");
    }
    auto say = [&](const std::string& text) {
        if (log) log(text);
    };
    const auto trainBaseline = runBenchmark(
        runsFor(spec, AlgorithmId::Teacher, spec.trainSeed, spec.trainRuns, nullptr));

    OptimizationResult result;
    auto evaluate = [&](const CostWeights& w, const std::string& origin) {
        const auto runs = runBenchmark(
            runsFor(spec, spec.algorithm, spec.trainSeed, spec.trainRuns, &w));
        result.candidates.push_back({w, origin, objective(runs, trainBaseline), -1});
        return result.candidates.back().train;
    };

    const CostWeights defaults;
    CostWeights best = defaults;
    double bestScore = evaluate(defaults, "default");

    std::mt19937 rng(static_cast<std::mt19937::result_type>(spec.searchSeed));
    for (int i = 0; i < spec.randomCandidates; ++i) {
        CostWeights w = defaults;
        for (int k = 0; k < kWeightCount; ++k) {
            // log uniform multiplier in [1/4, 4]
            weightRef(w, k) *= std::pow(4.0, 2.0 * uniform01(rng) - 1.0);
        }
        w.agingThreshold = 45 + static_cast<int>(uniform01(rng) * 136);  // 45..180
        const double score = evaluate(w, "random");
        if (score < bestScore) {
            bestScore = score;
            best = w;
        }
    }
    say("random search done, best training objective " + std::to_string(bestScore));

    for (int round = 0; round < spec.coordinateRounds; ++round) {
        for (int k = 0; k < kWeightCount; ++k) {
            for (double factor : {0.5, 2.0}) {
                CostWeights w = best;
                weightRef(w, k) *= factor;
                const double score = evaluate(w, "coordinate");
                if (score < bestScore) {
                    bestScore = score;
                    best = w;
                }
            }
        }
        say("coordinate round " + std::to_string(round + 1) + ", best training objective " +
            std::to_string(bestScore));
    }

    std::vector<std::size_t> order(result.candidates.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return result.candidates[a].train < result.candidates[b].train;
    });
    order.resize(std::min<std::size_t>(order.size(), std::max(1, spec.finalists)));
    if (std::find(order.begin(), order.end(), std::size_t{0}) == order.end()) order.push_back(0);

    const auto validationBaseline = runBenchmark(runsFor(
        spec, AlgorithmId::Teacher, spec.validationSeed, spec.validationRuns, nullptr));
    result.best = order.front();
    for (std::size_t i : order) {
        Candidate& c = result.candidates[i];
        c.validation = objective(runBenchmark(runsFor(spec, spec.algorithm, spec.validationSeed,
                                                      spec.validationRuns, &c.weights)),
                                 validationBaseline);
        if (result.candidates[result.best].validation < 0 ||
            c.validation < result.candidates[result.best].validation) {
            result.best = i;
        }
    }
    say("validation selected candidate " + std::to_string(result.best));

    result.testBaseline = runBenchmark(
        runsFor(spec, AlgorithmId::Teacher, spec.testSeed, spec.testRuns, nullptr));
    result.testDefault = runBenchmark(
        runsFor(spec, spec.algorithm, spec.testSeed, spec.testRuns, &defaults));
    result.testBest = runBenchmark(runsFor(spec, spec.algorithm, spec.testSeed, spec.testRuns,
                                           &result.candidates[result.best].weights));
    result.defaultTest = objective(result.testDefault, result.testBaseline);
    result.bestTest = objective(result.testBest, result.testBaseline);
    return result;
}

void writeCandidatesCsv(std::ostream& out, const OptimizationResult& result) {
    out << "index,origin,wEta,wLoad,wDirection,wStops,wUsage,wDistance,wWaiting,agingThreshold,"
           "train_objective,validation_objective,selected\n";
    out.precision(8);
    for (std::size_t i = 0; i < result.candidates.size(); ++i) {
        const Candidate& c = result.candidates[i];
        CostWeights w = c.weights;
        out << i << ',' << c.origin;
        for (int k = 0; k < kWeightCount; ++k) out << ',' << weightRef(w, k);
        out << ',' << w.agingThreshold << ',' << c.train << ',';
        if (c.validation >= 0) out << c.validation;
        out << ',' << (i == result.best ? 1 : 0) << '\n';
    }
}

}  // namespace elevate
