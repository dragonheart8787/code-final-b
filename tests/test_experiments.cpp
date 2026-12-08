// Scenarios, benchmark fairness, statistics and the weight optimiser.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>

#include "elevate/analytics/export.hpp"
#include "elevate/optimization/optimizer.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;

namespace {

std::vector<AlgorithmId> allAlgorithms() {
    std::vector<AlgorithmId> out;
    for (int a = 0; a < kAlgorithmCount; ++a) out.push_back(static_cast<AlgorithmId>(a));
    return out;
}

BenchmarkSpec smallSpec() {
    BenchmarkSpec spec;
    spec.algorithms = allAlgorithms();
    for (int s = 0; s < kScenarioCount - 1; ++s) spec.scenarios.push_back(static_cast<ScenarioId>(s));
    spec.runs = 3;
    spec.ticks = 1200;
    return spec;
}

}  // namespace

TEST(experiments, scenarios_have_their_documented_shape) {
    auto arrivalsOn = [](ScenarioId scenario, Tick ticks) {
        Simulation sim(scenarioConfig(scenario, AlgorithmId::Look, 21));
        std::map<int, int> byFloor;
        sim.setEventSink([&](const Event& e) {
            if (e.type == EventType::Arrive) ++byFloor[e.floor];
        });
        sim.run(ticks);
        return std::make_pair(sim.stats().offered, byFloor);
    };
    const auto low = arrivalsOn(ScenarioId::Low, 2000);
    CHECK(low.first > 140 && low.first < 260);  // about one person in ten ticks
    const auto overload = arrivalsOn(ScenarioId::Overload, 2000);
    CHECK(overload.first > 5500 && overload.first < 6500);

    Simulation evening(scenarioConfig(ScenarioId::EveningRush, AlgorithmId::Look, 21));
    CHECK_EQ(evening.activeCount(), 140);
    CHECK_EQ(evening.stayingTotal(), 140);
    CHECK_EQ(evening.stayingCount(kLobby), 0);

    Simulation event(scenarioConfig(ScenarioId::Event, AlgorithmId::Look, 21));
    event.run(499);
    const std::size_t before = event.queue(10).size();
    event.step();
    CHECK(event.queue(10).size() >= before + 20);  // burst on BF, up to the population cap

    // Morning rush: upper floors are the popular destinations.
    Simulation morning(scenarioConfig(ScenarioId::MorningRush, AlgorithmId::Look, 21));
    int upper = 0;
    int lower = 0;
    for (int t = 0; t < 600; ++t) {
        morning.step();
        for (int slot : morning.queue(kLobby)) {
            if (morning.passenger(slot).arrivalTick != morning.tick()) continue;
            (morning.passenger(slot).destination >= 6 ? upper : lower) += 1;
        }
    }
    CHECK(upper > 2 * lower);
}

TEST(experiments, offered_demand_is_identical_for_all_algorithms) {
    const auto results = runBenchmark(smallSpec());
    // 7 other algorithms plus the two Teacher variants.
    CHECK_EQ(results.size(), static_cast<std::size_t>(8 * 9 * 3));
    std::map<std::pair<int, std::uint64_t>, std::set<long long>> offered;
    for (const RunResult& r : results) {
        offered[{static_cast<int>(r.scenario), r.seed}].insert(r.metrics.offered);
    }
    for (const auto& entry : offered) CHECK_EQ(entry.second.size(), static_cast<std::size_t>(1));
}

TEST(experiments, results_do_not_depend_on_thread_count) {
    BenchmarkSpec one = smallSpec();
    one.threads = 1;
    BenchmarkSpec many = smallSpec();
    many.threads = 7;
    std::ostringstream a;
    std::ostringstream b;
    writeRunsCsv(a, one, runBenchmark(one));
    writeRunsCsv(b, many, runBenchmark(many));
    CHECK(a.str() == b.str());
    CHECK(a.str().size() > 1000);
}

TEST(experiments, drain_phase_serves_all_remaining_requests) {
    for (AlgorithmId algorithm : allAlgorithms()) {
        const RunResult r =
            runOne(scenarioConfig(ScenarioId::Overload, algorithm, 5), 1000, 20000);
        CHECK(r.drained);
        CHECK_EQ(r.metrics.unfinishedRequests, 0);
        CHECK(r.drainTicks > 0);
        CHECK(!r.metrics.intervened);
    }
}

TEST(experiments, summary_statistics) {
    const Summary s = summarize({2, 4, 4, 4, 5, 5, 7, 9});
    CHECK_EQ(s.n, 8);
    CHECK(s.mean == 5.0);
    CHECK(std::abs(s.sd - 2.13809) < 1e-4);
    CHECK(s.median == 4.5);
    CHECK(s.min == 2 && s.max == 9);
    const double half = 2.365 * s.sd / std::sqrt(8.0);
    CHECK(std::abs(s.ciHigh - (5.0 + half)) < 1e-9);
    CHECK(std::abs(s.ciLow - (5.0 - half)) < 1e-9);
    CHECK_EQ(summarize({}).n, 0);
    CHECK(summarize({3}).ciLow == 3.0);
}

TEST(experiments, comparison_against_the_teacher_baseline) {
    BenchmarkSpec spec;
    spec.algorithms = {AlgorithmId::Teacher, AlgorithmId::Look};
    spec.scenarios = {ScenarioId::Normal};
    spec.runs = 4;
    spec.ticks = 1500;
    const auto results = runBenchmark(spec);
    const auto comparisons = compareWithBaseline(results);
    CHECK(!comparisons.empty());
    std::set<std::pair<std::string, std::string>> pairs;
    for (const Comparison& c : comparisons) pairs.insert({c.variant, c.baseline});
    CHECK_EQ(pairs.size(), static_cast<std::size_t>(3));  // look x 2, teacher default x 1
    CHECK(pairs.count({"look", "teacher_or_unloading"}) == 1);
    CHECK(pairs.count({"look", "teacher_designated_only"}) == 1);
    for (const Comparison& c : comparisons) {
        CHECK(c.variant == "look" || c.variant == "teacher_or_unloading");
        if (c.variant == "teacher_or_unloading") CHECK(c.baseline == "teacher_designated_only");
        CHECK_EQ(c.pairedDifference.n, 4);
        CHECK(std::abs(c.pairedDifference.mean - (c.mean - c.baselineMean)) < 1e-6);
        if (c.baselineMean != 0) {
            CHECK((c.improvementPercent > 0) ==
                  (c.lowerIsBetter ? c.mean < c.baselineMean : c.mean > c.baselineMean));
        }
    }
    spec.algorithms = {AlgorithmId::Look};
    CHECK(compareWithBaseline(runBenchmark(spec)).empty());
    // A rule fixed by an override yields a single Teacher variant.
    spec.algorithms = {AlgorithmId::Teacher};
    spec.overrides = {{"lobbyBoardingRule", "designated_only"}};
    const auto fixed = runBenchmark(spec);
    CHECK_EQ(fixed.size(), static_cast<std::size_t>(4));
    for (const RunResult& r : fixed) CHECK(r.lobbyRule == LobbyBoardingRule::DesignatedOnly);
}

TEST(experiments, bad_overrides_are_reported) {
    BenchmarkSpec spec = smallSpec();
    spec.overrides = {{"capacity", "0"}};
    bool threw = false;
    try {
        runBenchmark(spec);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(experiments, objective_penalises_serving_fewer_people) {
    RunResult base;
    base.metrics.meanWaitWithPending = 100;
    base.metrics.p95Wait = 200;
    base.metrics.maxWait = 300;
    base.metrics.totalUsage = 1000;
    base.metrics.completedTrips = 500;
    RunResult faster = base;
    faster.metrics.meanWaitWithPending = 50;
    faster.metrics.p95Wait = 100;
    RunResult cheating = faster;
    cheating.metrics.completedTrips = 250;
    const double reference = objective({base}, {base});
    CHECK(std::abs(reference - 0.9) < 1e-9);
    CHECK(objective({faster}, {base}) < reference);
    CHECK(objective({cheating}, {base}) > reference);
}

TEST(experiments, optimiser_is_reproducible_and_keeps_seed_sets_apart) {
    OptimizerSpec spec;
    spec.scenarios = {ScenarioId::Normal};
    spec.randomCandidates = 3;
    spec.coordinateRounds = 1;
    spec.finalists = 2;
    spec.ticks = 600;
    spec.trainRuns = 2;
    spec.validationRuns = 2;
    spec.testRuns = 2;
    CHECK(spec.trainSeed + 999 < spec.validationSeed);
    CHECK(spec.validationSeed + 999 < spec.testSeed);
    const OptimizationResult first = optimizeWeights(spec);
    const OptimizationResult second = optimizeWeights(spec);
    CHECK_EQ(first.candidates.size(), static_cast<std::size_t>(1 + 3 + 14));
    CHECK_EQ(first.best, second.best);
    CHECK(first.bestTest == second.bestTest);
    CHECK(first.candidates[first.best].validation >= 0);
    for (const Candidate& c : first.candidates) {
        if (c.validation >= 0) CHECK(first.candidates[first.best].validation <= c.validation);
    }
    for (const RunResult& r : first.testBest) CHECK(r.seed >= spec.testSeed);
}

TEST(experiments, exports_are_well_formed) {
    Simulation sim(classicConfig(3));
    std::ostringstream events;
    writeEventsCsvHeader(events);
    sim.setEventSink([&](const Event& e) { writeEventCsv(events, e); });
    sim.run(100);
    std::ostringstream csv;
    std::ostringstream json;
    writeMetricsCsv(csv, sim);
    writeMetricsJson(json, sim);
    CHECK(csv.str().find("total_waiting_time,") != std::string::npos);
    CHECK(csv.str().find("usage_elevator_3,") != std::string::npos);
    CHECK(json.str().find("\"manual_intervention\": false") != std::string::npos);
    CHECK(events.str().find(",REQUEST,1F,") != std::string::npos);
    int braces = 0;
    for (char c : json.str()) braces += c == '{' ? 1 : (c == '}' ? -1 : 0);
    CHECK_EQ(braces, 0);
    std::ostringstream series;
    writeTimeSeriesHeader(series, 3);
    writeTimeSeriesRow(series, sim);
    const std::string text = series.str();
    const auto split = text.find('\n');
    auto commas = [](const std::string& s) { return std::count(s.begin(), s.end(), ','); };
    CHECK_EQ(commas(text.substr(0, split)), commas(text.substr(split + 1)));
}
