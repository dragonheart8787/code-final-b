#include "elevate/analytics/benchmark.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <map>
#include <mutex>
#include <ostream>
#include <stdexcept>
#include <thread>
#include <tuple>

namespace elevate {

namespace {

// Two sided 95 % Student t critical values for 1..30 degrees of freedom.
double tCritical(int df) {
    static const double table[] = {12.706, 4.303, 3.182, 2.776, 2.571, 2.447, 2.365, 2.306,
                                   2.262,  2.228, 2.201, 2.179, 2.160, 2.145, 2.131, 2.120,
                                   2.110,  2.101, 2.093, 2.086, 2.080, 2.074, 2.069, 2.064,
                                   2.060,  2.056, 2.052, 2.048, 2.045, 2.042};
    if (df < 1) return 0.0;
    if (df <= 30) return table[df - 1];
    if (df <= 60) return 2.000;
    return 1.960;
}

double quantile(const std::vector<double>& sorted, double q) {  // linear interpolation
    const double position = q * static_cast<double>(sorted.size() - 1);
    const auto low = static_cast<std::size_t>(position);
    const std::size_t high = std::min(low + 1, sorted.size() - 1);
    return sorted[low] + (position - static_cast<double>(low)) * (sorted[high] - sorted[low]);
}

double metricByName(const Metrics& m, const std::string& name) {
    for (const auto& entry : metricValues(m)) {
        if (entry.first == name) return entry.second;
    }
    return 0.0;
}

struct Compared {
    const char* name;
    bool lowerIsBetter;
};
const Compared kCompared[] = {
    {"mean_wait", true},          {"mean_wait_with_pending", true},
    {"p95_wait", true},           {"max_wait", true},
    {"completed_trips", false},   {"total_usage", true},
    {"travel_distance", true},    {"usage_imbalance", true},
    {"rejected", true},
};

// scenario, algorithm, Teacher variant (0 for every other algorithm)
using GroupKey = std::tuple<int, int, int>;

GroupKey keyOf(const RunResult& r) {
    return {static_cast<int>(r.scenario), static_cast<int>(r.algorithm),
            r.algorithm == AlgorithmId::Teacher ? static_cast<int>(r.lobbyRule) : 0};
}

std::map<GroupKey, std::vector<const RunResult*>> group(const std::vector<RunResult>& results) {
    std::map<GroupKey, std::vector<const RunResult*>> groups;
    for (const RunResult& r : results) groups[keyOf(r)].push_back(&r);
    return groups;
}

std::string labelOf(const RunResult& r) { return variantKey(r.algorithm, r.lobbyRule); }

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        if (static_cast<unsigned char>(c) >= 0x20) out.push_back(c);
    }
    return out;
}

}  // namespace

std::string variantKey(AlgorithmId algorithm, LobbyBoardingRule rule) {
    if (algorithm != AlgorithmId::Teacher) return algorithmKey(algorithm);
    return rule == LobbyBoardingRule::DesignatedOnly ? "teacher_designated_only"
                                                     : "teacher_or_unloading";
}

SimulationConfig benchmarkConfig(const BenchmarkSpec& spec, ScenarioId scenario,
                                 AlgorithmId algorithm, std::uint64_t seed) {
    SimulationConfig c = scenarioConfig(scenario, algorithm, seed);
    for (const auto& entry : spec.overrides) {
        if (!setConfigValue(c, entry.first, entry.second)) {
            throw std::invalid_argument("unknown setting or bad value: " + entry.first + "=" +
                                        entry.second);
        }
    }
    c.seed = seed;
    const std::string problem = validateConfig(c);
    if (!problem.empty()) throw std::invalid_argument(problem);
    return c;
}

RunResult runOne(const SimulationConfig& config, Tick ticks, Tick drainLimit) {
    Simulation sim(config);
    sim.run(ticks);
    RunResult result;
    result.scenario = config.scenario;
    result.algorithm = config.algorithm;
    result.lobbyRule = config.lobbyBoardingRule;
    result.seed = config.seed;
    if (drainLimit > 0) {
        sim.stopArrivals();
        while (result.drainTicks < drainLimit && sim.waitingCount() + sim.ridingCount() > 0) {
            sim.step();
            ++result.drainTicks;
        }
        result.drained = sim.waitingCount() + sim.ridingCount() == 0;
    }
    result.metrics = computeMetrics(sim);
    return result;
}

std::vector<RunResult> runBenchmark(const BenchmarkSpec& spec,
                                    const std::function<void(int, int)>& progress) {
    bool ruleFixed = !spec.bothTeacherRules;
    for (const auto& entry : spec.overrides) ruleFixed |= entry.first == "lobbyBoardingRule";

    std::vector<SimulationConfig> jobs;
    for (ScenarioId scenario : spec.scenarios) {
        for (AlgorithmId algorithm : spec.algorithms) {
            const int variants = algorithm == AlgorithmId::Teacher && !ruleFixed ? 2 : 1;
            for (int variant = 0; variant < variants; ++variant) {
                for (int run = 0; run < spec.runs; ++run) {
                    jobs.push_back(
                        benchmarkConfig(spec, scenario, algorithm, spec.firstSeed + run));
                    if (variants == 2) {
                        jobs.back().lobbyBoardingRule = static_cast<LobbyBoardingRule>(variant);
                    }
                }
            }
        }
    }
    std::vector<RunResult> results(jobs.size());
    if (jobs.empty()) return results;

    unsigned threads = spec.threads ? spec.threads : std::thread::hardware_concurrency();
    threads = std::max(1u, std::min<unsigned>(threads, static_cast<unsigned>(jobs.size())));

    std::atomic<std::size_t> next{0};
    std::mutex mutex;
    int done = 0;
    std::exception_ptr failure;
    auto worker = [&]() {
        for (std::size_t i = next++; i < jobs.size(); i = next++) {
            try {
                results[i] = runOne(jobs[i], spec.ticks, spec.drainLimit);
            } catch (...) {
                std::lock_guard<std::mutex> lock(mutex);
                if (!failure) failure = std::current_exception();
                return;
            }
            std::lock_guard<std::mutex> lock(mutex);
            ++done;
            if (progress) progress(done, static_cast<int>(jobs.size()));
        }
    };
    std::vector<std::thread> pool;
    for (unsigned t = 1; t < threads; ++t) pool.emplace_back(worker);
    worker();
    for (std::thread& t : pool) t.join();
    if (failure) std::rethrow_exception(failure);
    return results;
}

Summary summarize(std::vector<double> values) {
    Summary s;
    s.n = static_cast<int>(values.size());
    if (values.empty()) return s;
    std::sort(values.begin(), values.end());
    double sum = 0;
    for (double v : values) sum += v;
    s.mean = sum / s.n;
    double squares = 0;
    for (double v : values) squares += (v - s.mean) * (v - s.mean);
    s.sd = s.n > 1 ? std::sqrt(squares / (s.n - 1)) : 0.0;
    s.min = values.front();
    s.max = values.back();
    s.p25 = quantile(values, 0.25);
    s.median = quantile(values, 0.5);
    s.p75 = quantile(values, 0.75);
    const double half = s.n > 1 ? tCritical(s.n - 1) * s.sd / std::sqrt(s.n) : 0.0;
    s.ciLow = s.mean - half;
    s.ciHigh = s.mean + half;
    return s;
}

std::vector<Comparison> compareWithBaseline(const std::vector<RunResult>& results) {
    const auto groups = group(results);
    const int teacher = static_cast<int>(AlgorithmId::Teacher);
    std::vector<Comparison> out;
    for (const auto& entry : groups) {
        const int scenario = std::get<0>(entry.first);
        const int algorithm = std::get<1>(entry.first);
        const int variant = std::get<2>(entry.first);
        for (int rule = 0; rule < 2; ++rule) {
            // The Teacher rows: only "default variant against designated_only".
            if (algorithm == teacher &&
                (variant != static_cast<int>(LobbyBoardingRule::DesignatedOrUnloading) ||
                 rule != static_cast<int>(LobbyBoardingRule::DesignatedOnly))) {
                continue;
            }
            const auto baseline = groups.find({scenario, teacher, rule});
            if (baseline == groups.end()) continue;
            std::map<std::uint64_t, const RunResult*> bySeed;
            for (const RunResult* r : baseline->second) bySeed[r->seed] = r;

            for (const Compared& metric : kCompared) {
                Comparison c;
                c.scenario = static_cast<ScenarioId>(scenario);
                c.variant = labelOf(*entry.second.front());
                c.baseline = labelOf(*baseline->second.front());
                c.metric = metric.name;
                c.lowerIsBetter = metric.lowerIsBetter;
                std::vector<double> differences;
                double baseSum = 0;
                double sum = 0;
                for (const RunResult* r : entry.second) {
                    const auto pair = bySeed.find(r->seed);
                    if (pair == bySeed.end()) continue;
                    const double mine = metricByName(r->metrics, metric.name);
                    const double theirs = metricByName(pair->second->metrics, metric.name);
                    differences.push_back(mine - theirs);
                    baseSum += theirs;
                    sum += mine;
                    c.wins += (metric.lowerIsBetter ? mine < theirs : mine > theirs) ? 1 : 0;
                }
                if (differences.empty()) continue;
                c.baselineMean = baseSum / differences.size();
                c.mean = sum / differences.size();
                if (c.baselineMean != 0) {
                    const double change = (c.mean - c.baselineMean) / c.baselineMean * 100.0;
                    c.improvementPercent = metric.lowerIsBetter ? -change : change;
                }
                c.pairedDifference = summarize(differences);
                out.push_back(c);
            }
        }
    }
    return out;
}

void writeRunsCsv(std::ostream& out, const BenchmarkSpec& spec,
                  const std::vector<RunResult>& results) {
    out << "commit,scenario,algorithm,seed,drain_ticks,drained";
    const auto names = metricValues(Metrics{});
    for (const auto& n : names) out << ',' << n.first;
    out << '\n';
    out.precision(10);
    for (const RunResult& r : results) {
        out << spec.commit << ',' << scenarioKey(r.scenario) << ',' << labelOf(r)
            << ',' << r.seed << ',' << r.drainTicks << ',' << (r.drained ? 1 : 0);
        for (const auto& v : metricValues(r.metrics)) out << ',' << v.second;
        out << '\n';
    }
}

void writeSummaryCsv(std::ostream& out, const std::vector<RunResult>& results) {
    out << "scenario,algorithm,metric,n,mean,sd,min,p25,median,p75,max,ci95_low,ci95_high\n";
    out.precision(8);
    const auto names = metricValues(Metrics{});
    for (const auto& entry : group(results)) {
        for (std::size_t m = 0; m < names.size(); ++m) {
            std::vector<double> values;
            for (const RunResult* r : entry.second) values.push_back(metricValues(r->metrics)[m].second);
            const Summary s = summarize(values);
            out << scenarioKey(entry.second.front()->scenario) << ','
                << labelOf(*entry.second.front()) << ','
                << names[m].first << ',' << s.n << ',' << s.mean << ',' << s.sd << ',' << s.min
                << ',' << s.p25 << ',' << s.median << ',' << s.p75 << ',' << s.max << ','
                << s.ciLow << ',' << s.ciHigh << '\n';
        }
    }
}

void writeComparisonCsv(std::ostream& out, const std::vector<Comparison>& comparisons) {
    out << "scenario,algorithm,baseline,metric,lower_is_better,baseline_mean,mean,"
           "improvement_percent,"
           "paired_diff_mean,paired_diff_ci95_low,paired_diff_ci95_high,wins,n\n";
    out.precision(8);
    for (const Comparison& c : comparisons) {
        out << scenarioKey(c.scenario) << ',' << c.variant << ',' << c.baseline << ','
            << c.metric
            << ',' << (c.lowerIsBetter ? 1 : 0) << ',' << c.baselineMean << ',' << c.mean << ','
            << c.improvementPercent << ',' << c.pairedDifference.mean << ','
            << c.pairedDifference.ciLow << ',' << c.pairedDifference.ciHigh << ',' << c.wins << ','
            << c.pairedDifference.n << '\n';
    }
}

void writeBenchmarkJson(std::ostream& out, const BenchmarkSpec& spec,
                        const std::vector<RunResult>& results) {
    out.precision(8);
    out << "{\n  \"commit\": \"" << jsonEscape(spec.commit) << "\",\n";
    out << "  \"ticks\": " << spec.ticks << ",\n  \"runs\": " << spec.runs
        << ",\n  \"first_seed\": " << spec.firstSeed << ",\n  \"drain_limit\": " << spec.drainLimit
        << ",\n  \"overrides\": {";
    for (std::size_t i = 0; i < spec.overrides.size(); ++i) {
        out << (i ? ", " : "") << '"' << jsonEscape(spec.overrides[i].first) << "\": \""
            << jsonEscape(spec.overrides[i].second) << '"';
    }
    out << "},\n  \"results\": [\n";
    const auto groups = group(results);
    const auto names = metricValues(Metrics{});
    std::size_t index = 0;
    for (const auto& entry : groups) {
        out << "    {\"scenario\": \"" << scenarioKey(entry.second.front()->scenario)
            << "\", \"algorithm\": \"" << labelOf(*entry.second.front())
            << "\", \"metrics\": {";
        for (std::size_t m = 0; m < names.size(); ++m) {
            std::vector<double> values;
            for (const RunResult* r : entry.second) values.push_back(metricValues(r->metrics)[m].second);
            const Summary s = summarize(values);
            out << (m ? ", " : "") << '"' << names[m].first << "\": {\"mean\": " << s.mean
                << ", \"sd\": " << s.sd << ", \"median\": " << s.median
                << ", \"ci95\": [" << s.ciLow << ", " << s.ciHigh << "]}";
        }
        out << "}}" << (++index < groups.size() ? "," : "") << '\n';
    }
    out << "  ]\n}\n";
}

}  // namespace elevate
