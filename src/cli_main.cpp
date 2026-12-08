// elevate_cli: headless simulation, benchmarks and weight optimisation.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "elevate/analytics/benchmark.hpp"
#include "elevate/analytics/export.hpp"
#include "elevate/optimization/optimizer.hpp"
#include "elevate/simulation/persistence.hpp"
#include "elevate/ui/renderer.hpp"

#ifndef ELEVATE_GIT_COMMIT
#define ELEVATE_GIT_COMMIT "unknown"
#endif

namespace {

using namespace elevate;
namespace fs = std::filesystem;

const char* const kUsage =
    "usage: elevate_cli <command> [options]\n"
    "\n"
    "  list                       algorithms, scenarios and settings\n"
    "  run                        one headless simulation\n"
    "      --algorithm A --scenario S --seed N --ticks N --limit N\n"
    "      --drain N --set key=value --out DIR --events --save FILE\n"
    "  bench                      paired comparison over many seeds\n"
    "      --algorithms a,b|all --scenarios a,b|all --seed FIRST --runs N\n"
    "      --ticks N --limit N --drain N --set key=value --threads N --out DIR\n"
    "  optimize                   cost weight search (train / validation / test seeds)\n"
    "      --algorithm cost|predictive|adaptive --scenarios a,b --candidates N\n"
    "      --rounds N --ticks N --threads N --out DIR\n"
    "  snapshot                   print one screen as text\n"
    "      --algorithm A --scenario S --seed N --ticks N --width N --height N\n"
    "      --page building|statistics|inspect\n"
    "  replay FILE                load a save file and print its statistics\n"
    "\n"
    "  --commit TEXT overrides the build commit recorded in results.\n";

struct Options {
    std::string command;
    std::string file;
    std::vector<AlgorithmId> algorithms;
    std::vector<ScenarioId> scenarios;
    std::vector<std::pair<std::string, std::string>> overrides;
    std::uint64_t seed = 0;
    bool hasSeed = false;
    long long ticks = -1;
    long long runs = 30;
    long long drain = 0;
    long long threads = 0;
    long long candidates = 40;
    long long rounds = 2;
    long long width = 80;
    long long height = 24;
    std::string out;
    std::string save;
    std::string commit = ELEVATE_GIT_COMMIT;
    ui::Page page = ui::Page::Building;
    bool events = false;
};

[[noreturn]] void badArgument(const std::string& what) { throw std::invalid_argument(what); }

long long parseNumber(const std::string& flag, const std::string& text, long long low,
                      long long high) {
    std::size_t used = 0;
    long long value = 0;
    try {
        value = std::stoll(text, &used);
    } catch (const std::exception&) {
        badArgument(flag + " needs a number, got '" + text + "'");
    }
    if (used != text.size()) badArgument(flag + " needs a number, got '" + text + "'");
    if (value < low || value > high) {
        badArgument(flag + " must be " + std::to_string(low) + ".." + std::to_string(high));
    }
    return value;
}

std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    for (std::string part; std::getline(stream, part, ',');) parts.push_back(part);
    return parts;
}

Options parse(int argc, char** argv) {
    Options o;
    if (argc < 2) badArgument("missing command");
    o.command = argv[1];
    for (int i = 2; i < argc; ++i) {
        const std::string flag = argv[i];
        if (o.command == "replay" && o.file.empty() && flag.rfind("--", 0) != 0) {
            o.file = flag;
            continue;
        }
        if (flag == "--events") {
            o.events = true;
            continue;
        }
        if (i + 1 >= argc) badArgument(flag + " needs a value");
        const std::string value = argv[++i];
        if (flag == "--algorithm" || flag == "--algorithms") {
            for (const std::string& key : split(value)) {
                AlgorithmId id;
                if (key == "all") {
                    for (int a = 0; a < kAlgorithmCount; ++a) {
                        o.algorithms.push_back(static_cast<AlgorithmId>(a));
                    }
                } else if (parseAlgorithm(key, id)) {
                    o.algorithms.push_back(id);
                } else {
                    badArgument("unknown algorithm '" + key + "'");
                }
            }
        } else if (flag == "--scenario" || flag == "--scenarios") {
            for (const std::string& key : split(value)) {
                ScenarioId id;
                if (key == "all") {
                    for (int s = 0; s < kScenarioCount - 1; ++s) {  // Custom equals Normal
                        o.scenarios.push_back(static_cast<ScenarioId>(s));
                    }
                } else if (parseScenario(key, id)) {
                    o.scenarios.push_back(id);
                } else {
                    badArgument("unknown scenario '" + key + "'");
                }
            }
        } else if (flag == "--set") {
            const auto equals = value.find('=');
            SimulationConfig probe;
            if (equals == std::string::npos ||
                !setConfigValue(probe, value.substr(0, equals), value.substr(equals + 1))) {
                badArgument("--set needs a known key=value, got '" + value + "'");
            }
            o.overrides.emplace_back(value.substr(0, equals), value.substr(equals + 1));
        } else if (flag == "--seed") {
            o.seed = static_cast<std::uint64_t>(parseNumber(flag, value, 0, 1000000000000LL));
            o.hasSeed = true;
        } else if (flag == "--ticks") {
            o.ticks = parseNumber(flag, value, 0, 10000000);
        } else if (flag == "--limit") {
            parseNumber(flag, value, 0, 2000);
            o.overrides.emplace_back("populationCap", value);
        } else if (flag == "--runs") {
            o.runs = parseNumber(flag, value, 1, 10000);
        } else if (flag == "--drain") {
            o.drain = parseNumber(flag, value, 0, 1000000);
        } else if (flag == "--threads") {
            o.threads = parseNumber(flag, value, 0, 256);
        } else if (flag == "--candidates") {
            o.candidates = parseNumber(flag, value, 0, 10000);
        } else if (flag == "--rounds") {
            o.rounds = parseNumber(flag, value, 0, 20);
        } else if (flag == "--width") {
            o.width = parseNumber(flag, value, 1, 500);
        } else if (flag == "--height") {
            o.height = parseNumber(flag, value, 1, 200);
        } else if (flag == "--out") {
            o.out = value;
        } else if (flag == "--save") {
            o.save = value;
        } else if (flag == "--commit") {
            o.commit = value;
        } else if (flag == "--page") {
            if (value == "building") o.page = ui::Page::Building;
            else if (value == "statistics") o.page = ui::Page::Statistics;
            else if (value == "inspect") o.page = ui::Page::Inspect;
            else badArgument("unknown page '" + value + "'");
        } else {
            badArgument("unknown option " + flag);
        }
    }
    return o;
}

std::ofstream create(const std::string& directory, const std::string& name) {
    fs::create_directories(directory);
    std::ofstream out(fs::path(directory) / name, std::ios::trunc);
    if (!out) throw std::runtime_error("cannot write " + name + " in " + directory);
    return out;
}

SimulationConfig singleConfig(const Options& o) {
    BenchmarkSpec spec;
    spec.overrides = o.overrides;
    return benchmarkConfig(spec, o.scenarios.empty() ? ScenarioId::Normal : o.scenarios.front(),
                           o.algorithms.empty() ? AlgorithmId::Teacher : o.algorithms.front(),
                           o.hasSeed ? o.seed : 1);
}

void printSummary(const Simulation& sim) {
    std::cout << "algorithm " << algorithmName(sim.config().algorithm) << ", scenario "
              << scenarioName(sim.config().scenario) << ", seed " << sim.config().seed << ", ticks "
              << sim.tick() << "\n";
    for (const std::string& d : teacherDeviations(sim.config())) {
        std::cout << "deviates from assignment rules: " << d << "\n";
    }
    if (sim.hasManualIntervention()) std::cout << "NOTE: includes manual interventions\n";
    writeMetricsCsv(std::cout, sim);
}

int runCommand(const Options& o) {
    Simulation sim(singleConfig(o));
    const long long ticks = o.ticks < 0 ? 10000 : o.ticks;
    std::ofstream series;
    std::ofstream events;
    if (!o.out.empty()) {
        series = create(o.out, "timeseries.csv");
        writeTimeSeriesHeader(series, sim.config().building.elevators);
        if (o.events) {
            events = create(o.out, "events.csv");
            writeEventsCsvHeader(events);
            sim.setEventSink([&events](const Event& e) { writeEventCsv(events, e); });
        }
    }
    auto step = [&]() {
        sim.step();
        if (series.is_open()) writeTimeSeriesRow(series, sim);
    };
    for (long long t = 0; t < ticks; ++t) step();
    if (o.drain > 0) {
        sim.stopArrivals();
        for (long long t = 0; t < o.drain && sim.waitingCount() + sim.ridingCount() > 0; ++t) step();
    }
    printSummary(sim);
    if (!o.out.empty()) {
        auto csv = create(o.out, "metrics.csv");
        writeMetricsCsv(csv, sim);
        auto json = create(o.out, "metrics.json");
        writeMetricsJson(json, sim);
        std::cout << "written to " << o.out << "\n";
    }
    if (!o.save.empty()) {
        std::string error;
        if (!saveSimulationFile(sim, o.save, error)) throw std::runtime_error(error);
        std::cout << "saved " << o.save << "\n";
    }
    return 0;
}

int benchCommand(const Options& o) {
    BenchmarkSpec spec;
    spec.algorithms = o.algorithms;
    spec.scenarios = o.scenarios;
    if (spec.algorithms.empty()) {
        for (int a = 0; a < kAlgorithmCount; ++a) {
            spec.algorithms.push_back(static_cast<AlgorithmId>(a));
        }
    }
    if (spec.scenarios.empty()) spec.scenarios = {ScenarioId::Normal};
    spec.firstSeed = o.hasSeed ? o.seed : 4000;
    spec.runs = static_cast<int>(o.runs);
    spec.ticks = o.ticks < 0 ? 10000 : o.ticks;
    spec.drainLimit = o.drain;
    spec.overrides = o.overrides;
    spec.threads = static_cast<unsigned>(o.threads);
    spec.commit = o.commit;

    const auto results = runBenchmark(spec, [](int done, int total) {
        if (done % 50 == 0 || done == total) std::cerr << "\r" << done << "/" << total << std::flush;
    });
    std::cerr << "\n";

    std::printf("%-8s %-23s %9s %9s %8s %8s %8s %9s %6s\n", "scenario", "algorithm", "meanWait",
                "withPend", "p95", "max", "trips", "usage", "cv");
    for (std::size_t i = 0; i + spec.runs <= results.size(); i += spec.runs) {
        double sums[7] = {};
        for (int r = 0; r < spec.runs; ++r) {
            const Metrics& m = results[i + r].metrics;
            const double values[7] = {m.meanWait,
                                      m.meanWaitWithPending,
                                      m.p95Wait,
                                      m.maxWait,
                                      static_cast<double>(m.completedTrips),
                                      static_cast<double>(m.totalUsage),
                                      m.usageImbalance};
            for (int k = 0; k < 7; ++k) sums[k] += values[k] / spec.runs;
        }
        std::printf("%-8s %-23s %9.2f %9.2f %8.1f %8.1f %8.1f %9.0f %6.3f\n",
                    scenarioKey(results[i].scenario),
                    variantKey(results[i].algorithm, results[i].lobbyRule).c_str(), sums[0],
                    sums[1], sums[2], sums[3], sums[4], sums[5], sums[6]);
    }

    if (!o.out.empty()) {
        auto runs = create(o.out, "runs.csv");
        writeRunsCsv(runs, spec, results);
        auto summary = create(o.out, "summary.csv");
        writeSummaryCsv(summary, results);
        auto comparison = create(o.out, "comparison.csv");
        writeComparisonCsv(comparison, compareWithBaseline(results));
        auto json = create(o.out, "summary.json");
        writeBenchmarkJson(json, spec, results);
        std::cout << "written to " << o.out << "\n";
    }
    return 0;
}

int optimizeCommand(const Options& o) {
    OptimizerSpec spec;
    if (!o.algorithms.empty()) spec.algorithm = o.algorithms.front();
    if (spec.algorithm != AlgorithmId::Cost && spec.algorithm != AlgorithmId::Predictive &&
        spec.algorithm != AlgorithmId::Adaptive) {
        badArgument("optimize works with cost, predictive or adaptive");
    }
    if (!o.scenarios.empty()) spec.scenarios = o.scenarios;
    spec.randomCandidates = static_cast<int>(o.candidates);
    spec.coordinateRounds = static_cast<int>(o.rounds);
    if (o.ticks >= 0) spec.ticks = o.ticks;
    spec.threads = static_cast<unsigned>(o.threads);

    const OptimizationResult result =
        optimizeWeights(spec, [](const std::string& line) { std::cout << line << std::endl; });
    const Candidate& best = result.candidates[result.best];
    const CostWeights& w = best.weights;
    std::cout << "selected: wEta=" << w.eta << " wLoad=" << w.load << " wDirection=" << w.direction
              << " wStops=" << w.stops << " wUsage=" << w.usage << " wDistance=" << w.distance
              << " wWaiting=" << w.waiting << " agingThreshold=" << w.agingThreshold << "\n";
    std::cout << "objective on unseen test seeds (lower is better): default weights "
              << result.defaultTest << ", selected weights " << result.bestTest << "\n";
    if (!o.out.empty()) {
        auto candidates = create(o.out, "candidates.csv");
        writeCandidatesCsv(candidates, result);
        std::vector<RunResult> test = result.testBaseline;
        test.insert(test.end(), result.testDefault.begin(), result.testDefault.end());
        BenchmarkSpec info;
        info.commit = o.commit;
        auto runs = create(o.out, "test_default.csv");
        writeRunsCsv(runs, info, test);
        auto bestRuns = create(o.out, "test_selected.csv");
        writeRunsCsv(bestRuns, info, result.testBest);
        auto summary = create(o.out, "result.json");
        summary.precision(8);
        summary << "{\n  \"commit\": \"" << o.commit << "\",\n  \"algorithm\": \""
                << algorithmKey(spec.algorithm) << "\",\n  \"ticks\": " << spec.ticks
                << ",\n  \"train_seeds\": [" << spec.trainSeed << ", "
                << spec.trainSeed + spec.trainRuns - 1 << "],\n  \"validation_seeds\": ["
                << spec.validationSeed << ", " << spec.validationSeed + spec.validationRuns - 1
                << "],\n  \"test_seeds\": [" << spec.testSeed << ", "
                << spec.testSeed + spec.testRuns - 1 << "],\n  \"candidates\": "
                << result.candidates.size() << ",\n  \"selected\": {\"wEta\": " << w.eta
                << ", \"wLoad\": " << w.load << ", \"wDirection\": " << w.direction
                << ", \"wStops\": " << w.stops << ", \"wUsage\": " << w.usage
                << ", \"wDistance\": " << w.distance << ", \"wWaiting\": " << w.waiting
                << ", \"agingThreshold\": " << w.agingThreshold
                << "},\n  \"test_objective_default\": " << result.defaultTest
                << ",\n  \"test_objective_selected\": " << result.bestTest << "\n}\n";
        std::cout << "written to " << o.out << "\n";
    }
    return 0;
}

int snapshotCommand(const Options& o) {
    Simulation sim(singleConfig(o));
    sim.run(o.ticks < 0 ? 300 : o.ticks);
    ui::Canvas canvas(static_cast<int>(o.width), static_cast<int>(o.height));
    ui::ViewState view;
    view.page = o.page;
    view.mode = teacherDeviations(sim.config()).empty() ? "CLASSIC" : "ADVANCED";
    ui::renderSimulation(canvas, sim, view);
    std::cout << canvas.toString();
    return 0;
}

int listCommand() {
    std::cout << "algorithms:\n";
    for (int a = 0; a < kAlgorithmCount; ++a) {
        std::cout << "  " << algorithmKey(static_cast<AlgorithmId>(a)) << "  "
                  << algorithmName(static_cast<AlgorithmId>(a)) << "\n";
    }
    std::cout << "scenarios:\n";
    for (int s = 0; s < kScenarioCount; ++s) {
        std::cout << "  " << scenarioKey(static_cast<ScenarioId>(s)) << "  "
                  << scenarioName(static_cast<ScenarioId>(s)) << "\n";
    }
    std::cout << "settings for --set (assignment defaults):\n";
    const SimulationConfig c = classicConfig(1);
    for (const std::string& key : configKeys()) {
        std::cout << "  " << key << "=" << getConfigValue(c, key) << "\n";
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc >= 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "help")) {
            std::cout << kUsage;
            return 0;
        }
        const Options o = parse(argc, argv);
        if (o.command == "list") return listCommand();
        if (o.command == "run") return runCommand(o);
        if (o.command == "bench") return benchCommand(o);
        if (o.command == "optimize") return optimizeCommand(o);
        if (o.command == "snapshot") return snapshotCommand(o);
        if (o.command == "replay") {
            if (o.file.empty()) badArgument("replay needs a file");
            std::string error;
            const auto sim = loadSimulationFile(o.file, error);
            if (!sim) throw std::runtime_error(error);
            printSummary(*sim);
            return 0;
        }
        badArgument("unknown command '" + o.command + "'");
    } catch (const std::invalid_argument& error) {
        std::cerr << "error: " << error.what() << "\n\n" << kUsage;
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << "\n";
        return 1;
    }
}
