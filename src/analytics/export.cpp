#include "elevate/analytics/export.hpp"

#include <fstream>
#include <ostream>

namespace elevate {

void writeMetricsCsv(std::ostream& out, const Simulation& sim) {
    const Metrics m = computeMetrics(sim);
    out.precision(10);
    out << "metric,value\n";
    out << "algorithm," << algorithmKey(sim.config().algorithm) << '\n';
    out << "scenario," << scenarioKey(sim.config().scenario) << '\n';
    out << "seed," << sim.config().seed << '\n';
    out << "lobby_boarding_rule," << lobbyRuleKey(sim.config().lobbyBoardingRule) << '\n';
    out << "manual_intervention," << (m.intervened ? 1 : 0) << '\n';
    for (const auto& v : metricValues(m)) out << v.first << ',' << v.second << '\n';
    for (std::size_t i = 0; i < m.usagePerCar.size(); ++i) {
        out << "usage_elevator_" << i + 1 << ',' << m.usagePerCar[i] << '\n';
    }
}

void writeMetricsJson(std::ostream& out, const Simulation& sim) {
    const Metrics m = computeMetrics(sim);
    out.precision(10);
    out << "{\n  \"algorithm\": \"" << algorithmKey(sim.config().algorithm) << "\",\n";
    out << "  \"scenario\": \"" << scenarioKey(sim.config().scenario) << "\",\n";
    out << "  \"seed\": " << sim.config().seed << ",\n";
    out << "  \"lobby_boarding_rule\": \"" << lobbyRuleKey(sim.config().lobbyBoardingRule)
        << "\",\n";
    out << "  \"manual_intervention\": " << (m.intervened ? "true" : "false") << ",\n";
    out << "  \"metrics\": {";
    const auto values = metricValues(m);
    for (std::size_t i = 0; i < values.size(); ++i) {
        out << (i ? "," : "") << "\n    \"" << values[i].first << "\": " << values[i].second;
    }
    out << "\n  },\n  \"usage_per_elevator\": [";
    for (std::size_t i = 0; i < m.usagePerCar.size(); ++i) out << (i ? ", " : "") << m.usagePerCar[i];
    out << "],\n  \"waiting_histogram\": [";
    const auto& counts = sim.stats().waits.counts();
    for (std::size_t i = 0; i < counts.size(); ++i) out << (i ? "," : "") << counts[i];
    out << "]\n}\n";
}

void writeEventsCsvHeader(std::ostream& out) { out << "tick,event,floor,elevator,passenger\n"; }

void writeEventCsv(std::ostream& out, const Event& e) {
    out << e.tick << ',' << toString(e.type) << ',';
    if (e.floor >= 0) out << floorLabel(e.floor);
    out << ',';
    if (e.car >= 0) out << e.car + 1;
    out << ',';
    if (e.passenger != 0) out << e.passenger;
    out << '\n';
}

void writeTimeSeriesHeader(std::ostream& out, int elevators) {
    out << "tick,active,waiting,riding,staying,completed_trips,exited,rejected";
    for (int i = 1; i <= elevators; ++i) {
        out << ",e" << i << "_floor,e" << i << "_load,e" << i << "_usage,e" << i << "_state";
    }
    out << '\n';
}

void writeTimeSeriesRow(std::ostream& out, const Simulation& sim) {
    const Statistics& s = sim.stats();
    out << sim.tick() << ',' << sim.activeCount() << ',' << sim.waitingCount() << ','
        << sim.ridingCount() << ',' << sim.stayingTotal() << ',' << s.completedTrips << ','
        << s.exited << ',' << s.rejected;
    for (const Elevator& e : sim.elevators()) {
        out << ',' << floorLabel(e.floor) << ',' << e.load() << ',' << e.totalUsage << ','
            << toString(e.state);
    }
    out << '\n';
}

std::string exportSnapshot(const Simulation& sim, const std::string& prefix) {
    std::ofstream csv(prefix + "_metrics.csv", std::ios::trunc);
    std::ofstream json(prefix + "_metrics.json", std::ios::trunc);
    std::ofstream events(prefix + "_events.csv", std::ios::trunc);
    if (!csv || !json || !events) return "cannot create export files at " + prefix;
    writeMetricsCsv(csv, sim);
    writeMetricsJson(json, sim);
    writeEventsCsvHeader(events);
    for (const Event& e : sim.recentEvents()) writeEventCsv(events, e);
    if (!csv || !json || !events) return "write failed";
    return {};
}

}  // namespace elevate
