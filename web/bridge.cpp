#include "bridge.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "elevate/analytics/metrics.hpp"
#include "elevate/simulation/persistence.hpp"
#include "elevate/ui/session.hpp"

namespace {

using namespace elevate;

std::unique_ptr<ui::Session> gSession;
std::string gError;
std::string gText;  // backing storage of returned strings

int currentSpeedIndex() {
    if (!gSession) return 2;
    for (int i = 0; i < ui::Session::kSpeedCount; ++i) {
        if (ui::Session::speed(i) == gSession->view().ticksPerSecond) return i;
    }
    return 2;
}

void start(std::unique_ptr<Simulation> sim, ui::SessionMode mode) {
    const int speed = currentSpeedIndex();
    gSession = std::make_unique<ui::Session>(std::move(sim), mode, "elevate.sav", speed);
}

std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        if (static_cast<unsigned char>(c) >= 0x20) out.push_back(c);
    }
    return out + "\"";
}

std::string number(double v) {
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.6g", v);
    return buffer;
}

std::string floorSymbols(FloorMask mask) {
    std::string out;
    for (int f = 0; f < kFloors; ++f) {
        if (mask & floorBit(f)) out.push_back(floorSymbol(f));
    }
    return out;
}

// Passenger ids as a JSON array: they let the page tell who stepped in or out.
template <class Slots>
std::string ids(const Simulation& sim, const Slots& slots) {
    std::string out = "[";
    for (int slot : slots) {
        if (out.size() > 1) out.push_back(',');
        out += std::to_string(sim.passenger(slot).id);
    }
    return out + "]";
}

std::string snapshot() {
    const Simulation& sim = gSession->simulation();
    const ui::ViewState& view = gSession->view();
    const SimulationConfig& config = sim.config();
    const Metrics m = computeMetrics(sim);
    std::ostringstream o;
    o << "{\"tick\":" << sim.tick() << ",\"paused\":" << (view.paused ? "true" : "false")
      << ",\"speed\":" << view.ticksPerSecond << ",\"mode\":" << quoted(view.mode)
      << ",\"message\":" << quoted(view.message)
      << ",\"seed\":" << quoted(std::to_string(config.seed))
      << ",\"algorithm\":" << quoted(algorithmKey(config.algorithm))
      << ",\"algorithmName\":" << quoted(algorithmName(config.algorithm))
      << ",\"scenario\":" << quoted(scenarioKey(config.scenario))
      << ",\"scenarioName\":" << quoted(scenarioName(config.scenario))
      << ",\"lobbyRule\":" << quoted(lobbyRuleKey(config.lobbyBoardingRule))
      << ",\"intervened\":" << (sim.hasManualIntervention() ? "true" : "false")
      << ",\"ticksPerFloor\":" << config.building.ticksPerFloor
      << ",\"starvationThreshold\":" << config.starvationThreshold
      << ",\"deviations\":[";
    const auto deviations = teacherDeviations(config);
    for (std::size_t i = 0; i < deviations.size(); ++i) o << (i ? "," : "") << quoted(deviations[i]);

    o << "],\"metrics\":{\"active\":" << sim.activeCount()
      << ",\"cap\":" << config.building.populationCap << ",\"waiting\":" << sim.waitingCount()
      << ",\"riding\":" << sim.ridingCount() << ",\"staying\":" << sim.stayingTotal()
      << ",\"rejected\":" << m.rejected << ",\"meanWait\":" << number(m.meanWait)
      << ",\"meanWaitWithPending\":" << number(m.meanWaitWithPending)
      << ",\"p95Wait\":" << number(m.p95Wait) << ",\"maxWait\":" << number(m.maxWait)
      << ",\"totalWaitingTime\":" << m.totalWaitingTime
      << ",\"meanWaitPerPassenger\":" << number(m.meanWaitPerPassenger)
      << ",\"completedTrips\":" << m.completedTrips
      << ",\"completedPassengers\":" << m.completedPassengers << ",\"totalUsage\":" << m.totalUsage
      << ",\"utilization\":" << number(m.utilization) << "},\"floors\":[";
    // Who is staying where, in order of passenger number.
    std::array<std::vector<std::uint64_t>, kFloors> staying;
    for (int slot : sim.activeSlots()) {
        const Passenger& p = sim.passenger(slot);
        if (p.state == PassengerState::Staying) staying[p.floor].push_back(p.id);
    }
    for (int f = 0; f < kFloors; ++f) {
        std::string waiting;
        for (int slot : sim.queue(f)) waiting.push_back(floorSymbol(sim.passenger(slot).destination));
        o << (f ? "," : "") << "{\"label\":" << quoted(floorLabel(f))
          << ",\"waiting\":" << quoted(waiting) << ",\"staying\":" << sim.stayingCount(f)
          << ",\"assignee\":" << sim.hallAssignee(f) + 1
          << ",\"queue\":" << ids(sim, sim.queue(f)) << ",\"waited\":[";
        for (std::size_t i = 0; i < sim.queue(f).size(); ++i) {  // ticks, same order as queue
            o << (i ? "," : "") << sim.tick() - sim.passenger(sim.queue(f)[i]).waitStartTick;
        }
        std::sort(staying[f].begin(), staying[f].end());
        o << "],\"stayingIds\":[";
        for (std::size_t i = 0; i < staying[f].size(); ++i) o << (i ? "," : "") << staying[f][i];
        o << "]}";
    }
    o << "],\"cars\":[";
    for (const Elevator& e : sim.elevators()) {
        std::string riders;
        for (int slot : e.onboard) riders.push_back(floorSymbol(sim.passenger(slot).destination));
        const std::string boardingOrder = riders;  // same order as riderIds
        std::sort(riders.begin(), riders.end());
        o << (e.id ? "," : "") << "{\"floor\":" << e.floor << ",\"state\":" << quoted(toString(e.state))
          << ",\"direction\":" << quoted(toString(e.direction)) << ",\"load\":" << e.load()
          << ",\"loadSymbol\":" << quoted(std::string(1, loadSymbol(e.load())))
          << ",\"capacity\":" << e.capacity << ",\"riders\":" << quoted(riders)
          << ",\"calls\":" << quoted(floorSymbols(carCallMask(sim, e.id)))
          << ",\"stops\":" << quoted(floorSymbols(targetMask(sim, e.id)))
          << ",\"usage\":" << e.totalUsage << ",\"distance\":" << e.totalDistance
          << ",\"trips\":" << e.completedTrips
          << ",\"riderIds\":" << ids(sim, e.onboard)
          << ",\"riderTo\":" << quoted(boardingOrder)
          << ",\"moveRemaining\":" << e.moveRemaining
          << ",\"doorRemaining\":" << e.doorRemaining
          << ",\"doorElapsed\":" << e.doorElapsed << "}";
    }
    o << "]}";
    return o.str();
}

bool forwardedKey(int key) {
    if (key == ' ' || key == '-' || key == '+' || key == '=' || key == '[' || key == ']')
        return true;
    if (key >= '0' && key <= '9') return true;
    for (const char* c = "abcABCnNrRmMfFeE"; *c != '\0'; ++c) {
        if (key == *c) return true;
    }
    return false;
}

}  // namespace

EL_EXPORT int el_new(int mode, const char* algorithm, const char* scenario, const char* rule,
                     const char* seed) {
    gError.clear();
    try {
        SimulationConfig parsed;
        if (!setConfigValue(parsed, "seed", seed)) {
            gError = "seed must be a non-negative integer";
            return 0;
        }
        if (mode == 0) {
            start(std::make_unique<Simulation>(classicConfig(parsed.seed)),
                  ui::SessionMode::Classic);
            return 1;
        }
        AlgorithmId algorithmId = AlgorithmId::Teacher;
        ScenarioId scenarioId = ScenarioId::Normal;
        LobbyBoardingRule lobbyRule = LobbyBoardingRule::DesignatedOrUnloading;
        if (!parseAlgorithm(algorithm, algorithmId) || !parseScenario(scenario, scenarioId) ||
            !parseLobbyRule(rule, lobbyRule)) {
            gError = "unknown algorithm, scenario or lobby rule";
            return 0;
        }
        SimulationConfig config = scenarioConfig(scenarioId, algorithmId, parsed.seed);
        config.lobbyBoardingRule = lobbyRule;
        start(std::make_unique<Simulation>(config), ui::SessionMode::Advanced);
        return 1;
    } catch (const std::exception& error) {
        gError = error.what();
        return 0;
    }
}

EL_EXPORT const char* el_error() { return gError.c_str(); }

EL_EXPORT void el_key(int key) {
    if (gSession && forwardedKey(key)) gSession->handleKey(key);
}

EL_EXPORT void el_advance(double seconds) {
    if (gSession && seconds > 0) gSession->advance(seconds);
}

EL_EXPORT void el_steps(int count) {
    for (int i = 0; gSession && i < count; ++i) gSession->handleKey('n');
}

EL_EXPORT int el_choose_algorithm(const char* key) {
    AlgorithmId id;
    return gSession && parseAlgorithm(key, id) && gSession->chooseAlgorithm(id) ? 1 : 0;
}

EL_EXPORT int el_choose_scenario(const char* key) {
    ScenarioId id;
    return gSession && parseScenario(key, id) && gSession->chooseScenario(id) ? 1 : 0;
}

EL_EXPORT int el_toggle_elevator(int car) {
    return gSession && gSession->toggleElevator(car) ? 1 : 0;
}

EL_EXPORT const char* el_state() {
    gText = gSession ? snapshot() : std::string("null");
    return gText.c_str();
}

EL_EXPORT const char* el_options() {
    std::ostringstream o;
    o << "{\"algorithms\":[";
    for (int a = 0; a < kAlgorithmCount; ++a) {
        const auto id = static_cast<AlgorithmId>(a);
        o << (a ? "," : "") << "{\"key\":" << quoted(algorithmKey(id))
          << ",\"name\":" << quoted(algorithmName(id)) << "}";
    }
    // Like the terminal's Advanced Mode, "custom" is not offered.
    o << "],\"scenarios\":[";
    for (int s = 0; s < kScenarioCount - 1; ++s) {
        const auto id = static_cast<ScenarioId>(s);
        o << (s ? "," : "") << "{\"key\":" << quoted(scenarioKey(id))
          << ",\"name\":" << quoted(scenarioName(id)) << "}";
    }
    o << "],\"lobbyRules\":["
      << quoted(lobbyRuleKey(LobbyBoardingRule::DesignatedOrUnloading)) << ","
      << quoted(lobbyRuleKey(LobbyBoardingRule::DesignatedOnly)) << "],\"floors\":[";
    for (int f = 0; f < kFloors; ++f) {
        o << (f ? "," : "") << "{\"label\":" << quoted(floorLabel(f))
          << ",\"symbol\":" << quoted(std::string(1, floorSymbol(f))) << "}";
    }
    o << "]}";
    gText = o.str();
    return gText.c_str();
}

EL_EXPORT const char* el_hash() {
    gText = gSession ? std::to_string(gSession->simulation().stateHash()) : std::string();
    return gText.c_str();
}

EL_EXPORT const char* el_save() {
    gError.clear();
    std::ostringstream out;
    if (!gSession || !saveSimulation(gSession->simulation(), out, gError)) {
        gText.clear();
    } else {
        gText = out.str();
    }
    return gText.c_str();
}

EL_EXPORT int el_load(const char* text) {
    gError.clear();
    try {
        std::istringstream in(text);
        auto sim = loadSimulation(in, gError);
        if (!sim) return 0;
        // Same rule as "Load Simulation" in the terminal menu; starts paused.
        const ui::SessionMode mode = teacherDeviations(sim->config()).empty()
                                         ? ui::SessionMode::Classic
                                         : ui::SessionMode::Advanced;
        start(std::move(sim), mode);
        gSession->handleKey(' ');
        return 1;
    } catch (const std::exception& error) {
        gError = error.what();
        return 0;
    }
}
