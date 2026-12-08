#include "elevate/core/config.hpp"

#include <cstdlib>
#include <ostream>
#include <sstream>

namespace elevate {

namespace {

const char* const kAlgorithmKeys[kAlgorithmCount] = {"teacher", "fcfs",  "nearest",    "scan",
                                                     "look",    "cost",  "predictive", "adaptive"};
const char* const kAlgorithmNames[kAlgorithmCount] = {
    "Teacher Baseline", "FCFS", "Nearest Elevator", "SCAN",
    "LOOK",             "Cost-Based", "Predictive", "Adaptive"};
const char* const kScenarioKeys[kScenarioCount] = {
    "normal", "morning", "evening", "lunch", "event", "low", "overload", "failure", "custom"};
const char* const kScenarioNames[kScenarioCount] = {
    "Normal Traffic", "Morning Rush", "Evening Rush",     "Lunch Traffic", "Event Traffic",
    "Low Traffic",    "Overload",     "Elevator Failure", "Custom"};

std::ostream& operator<<(std::ostream& os, LobbyBoardingRule rule) {
    return os << lobbyRuleKey(rule);
}

// Single list of every configurable field; Visitor receives (name, reference).
template <class Config, class Visitor>
void visitFields(Config& c, Visitor&& v) {
    v("seed", c.seed);
    v("lobbyBoardingRule", c.lobbyBoardingRule);
    v("elevators", c.building.elevators);
    v("capacity", c.building.capacity);
    v("ticksPerFloor", c.building.ticksPerFloor);
    v("populationCap", c.building.populationCap);
    v("minDoorTicks", c.building.minDoorTicks);
    v("doorTenthsPerPerson", c.building.doorTenthsPerPerson);
    v("arrivalsMin", c.traffic.arrivalsMin);
    v("arrivalsMax", c.traffic.arrivalsMax);
    v("arrivalPercent", c.traffic.arrivalPercent);
    for (int f = 1; f < kFloors; ++f) {
        v((std::string("weight") + floorLabel(f)).c_str(), c.traffic.destinationWeight[f]);
    }
    v("stayMin", c.traffic.stayMin);
    v("stayMax", c.traffic.stayMax);
    v("returnPercent", c.traffic.returnPercent);
    v("initialPopulation", c.traffic.initialPopulation);
    v("initialStayMin", c.traffic.initialStayMin);
    v("initialStayMax", c.traffic.initialStayMax);
    v("burstPeriod", c.traffic.burstPeriod);
    v("burstSize", c.traffic.burstSize);
    v("burstFloor", c.traffic.burstFloor);
    v("failurePeriod", c.traffic.failurePeriod);
    v("failureDuration", c.traffic.failureDuration);
    v("failurePerMille", c.traffic.failurePerMille);
    v("wEta", c.weights.eta);
    v("wLoad", c.weights.load);
    v("wDirection", c.weights.direction);
    v("wStops", c.weights.stops);
    v("wUsage", c.weights.usage);
    v("wDistance", c.weights.distance);
    v("wWaiting", c.weights.waiting);
    v("agingThreshold", c.weights.agingThreshold);
    v("starvationThreshold", c.starvationThreshold);
}

bool parseInto(const std::string& text, int& out) {
    char* end = nullptr;
    const long v = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != '\0' || v < -1000000000L || v > 1000000000L) return false;
    out = static_cast<int>(v);
    return true;
}

bool parseInto(const std::string& text, std::uint64_t& out) {
    if (text.empty() || text[0] == '-') return false;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text.c_str(), &end, 10);
    if (*end != '\0') return false;
    out = v;
    return true;
}

bool parseInto(const std::string& text, LobbyBoardingRule& out) {
    return parseLobbyRule(text, out);
}

bool parseInto(const std::string& text, double& out) {
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    if (text.empty() || *end != '\0' || !(v >= -1e9 && v <= 1e9)) return false;
    out = v;
    return true;
}

}  // namespace

const char* algorithmKey(AlgorithmId id) { return kAlgorithmKeys[static_cast<int>(id)]; }
const char* algorithmName(AlgorithmId id) { return kAlgorithmNames[static_cast<int>(id)]; }
const char* scenarioKey(ScenarioId id) { return kScenarioKeys[static_cast<int>(id)]; }
const char* scenarioName(ScenarioId id) { return kScenarioNames[static_cast<int>(id)]; }

const char* lobbyRuleKey(LobbyBoardingRule rule) {
    switch (rule) {
        case LobbyBoardingRule::DesignatedOrUnloading: return "designated_or_unloading";
        case LobbyBoardingRule::DesignatedOnly: return "designated_only";
    }
    return "invalid";
}

bool parseLobbyRule(const std::string& key, LobbyBoardingRule& out) {
    for (LobbyBoardingRule rule :
         {LobbyBoardingRule::DesignatedOrUnloading, LobbyBoardingRule::DesignatedOnly}) {
        if (key == lobbyRuleKey(rule)) {
            out = rule;
            return true;
        }
    }
    return false;
}

bool parseAlgorithm(const std::string& key, AlgorithmId& out) {
    for (int i = 0; i < kAlgorithmCount; ++i) {
        if (key == kAlgorithmKeys[i]) {
            out = static_cast<AlgorithmId>(i);
            return true;
        }
    }
    return false;
}

bool parseScenario(const std::string& key, ScenarioId& out) {
    for (int i = 0; i < kScenarioCount; ++i) {
        if (key == kScenarioKeys[i]) {
            out = static_cast<ScenarioId>(i);
            return true;
        }
    }
    return false;
}

TrafficConfig trafficFor(ScenarioId id) {
    TrafficConfig t;  // defaults are the assignment's Normal traffic
    switch (id) {
        case ScenarioId::Normal:
        case ScenarioId::Custom:
            break;
        case ScenarioId::MorningRush:
            t.arrivalsMin = 0;
            t.arrivalsMax = 4;
            t.destinationWeight = {0, 1, 1, 1, 1, 1, 3, 3, 3, 3, 3, 3};
            t.returnPercent = 30;
            t.stayMin = 80;
            t.stayMax = 200;
            break;
        case ScenarioId::EveningRush:
            t.arrivalPercent = 10;
            t.arrivalsMin = 1;
            t.arrivalsMax = 1;
            t.initialPopulation = 140;
            t.initialStayMin = 1;
            t.initialStayMax = 200;
            t.returnPercent = 97;
            break;
        case ScenarioId::Lunch:
            t.arrivalPercent = 30;
            t.arrivalsMin = 1;
            t.arrivalsMax = 2;
            t.initialPopulation = 80;
            t.returnPercent = 35;
            t.stayMin = 20;
            t.stayMax = 60;
            break;
        case ScenarioId::Event:
            t.arrivalPercent = 20;
            t.arrivalsMin = 1;
            t.arrivalsMax = 1;
            t.burstPeriod = 500;
            t.burstSize = 50;
            t.burstFloor = 10;
            break;
        case ScenarioId::Low:
            t.arrivalPercent = 10;
            t.arrivalsMin = 1;
            t.arrivalsMax = 1;
            break;
        case ScenarioId::Overload:
            t.arrivalsMin = 2;
            t.arrivalsMax = 4;
            break;
        case ScenarioId::Failure:
            t.arrivalPercent = 50;
            t.arrivalsMin = 1;
            t.arrivalsMax = 1;
            t.failurePeriod = 1000;
            t.failureDuration = 300;
            break;
    }
    return t;
}

SimulationConfig classicConfig(std::uint64_t seed) {
    SimulationConfig c;
    c.seed = seed;
    return c;
}

SimulationConfig scenarioConfig(ScenarioId scenario, AlgorithmId algorithm, std::uint64_t seed) {
    SimulationConfig c;
    c.seed = seed;
    c.scenario = scenario;
    c.algorithm = algorithm;
    c.traffic = trafficFor(scenario);
    return c;
}

std::string validateConfig(const SimulationConfig& c) {
    const BuildingConfig& b = c.building;
    const TrafficConfig& t = c.traffic;
    if (c.lobbyBoardingRule != LobbyBoardingRule::DesignatedOrUnloading &&
        c.lobbyBoardingRule != LobbyBoardingRule::DesignatedOnly)
        return "unknown lobbyBoardingRule";
    if (b.elevators < 1 || b.elevators > kMaxElevators) return "elevators must be 1..8";
    if (b.capacity < 1 || b.capacity > 40) return "capacity must be 1..40";
    if (b.ticksPerFloor < 1 || b.ticksPerFloor > 20) return "ticksPerFloor must be 1..20";
    if (b.populationCap < 0 || b.populationCap > 2000) return "populationCap must be 0..2000";
    if (b.minDoorTicks < 1 || b.minDoorTicks > 100) return "minDoorTicks must be 1..100";
    if (b.doorTenthsPerPerson < 0 || b.doorTenthsPerPerson > 1000)
        return "doorTenthsPerPerson must be 0..1000";
    if (t.arrivalsMin < 0 || t.arrivalsMax < t.arrivalsMin || t.arrivalsMax > 100)
        return "arrivals must satisfy 0 <= arrivalsMin <= arrivalsMax <= 100";
    if (t.arrivalPercent < 0 || t.arrivalPercent > 100) return "arrivalPercent must be 0..100";
    long long weightSum = 0;
    for (int f = 1; f < kFloors; ++f) {
        if (t.destinationWeight[f] < 0 || t.destinationWeight[f] > 1000)
            return "destination weights must be 0..1000";
        weightSum += t.destinationWeight[f];
    }
    if (weightSum <= 0) return "at least one destination weight must be positive";
    if (t.stayMin < 1 || t.stayMax < t.stayMin || t.stayMax > 100000)
        return "stay time must satisfy 1 <= stayMin <= stayMax";
    if (t.returnPercent < 0 || t.returnPercent > 100) return "returnPercent must be 0..100";
    if (t.initialPopulation < 0 || t.initialPopulation > b.populationCap)
        return "initialPopulation must be 0..populationCap";
    if (t.initialStayMin < 1 || t.initialStayMax < t.initialStayMin)
        return "initial stay must satisfy 1 <= initialStayMin <= initialStayMax";
    if (t.burstPeriod < 0 || t.burstSize < 0 || t.burstSize > 2000) return "invalid burst settings";
    if (!isFloor(t.burstFloor) || t.burstFloor == kLobby) return "burstFloor must be 1..11";
    if (t.failurePeriod < 0 || t.failureDuration < 0) return "invalid failure schedule";
    if (t.failurePerMille < 0 || t.failurePerMille > 1000) return "failurePerMille must be 0..1000";
    if (c.weights.agingThreshold < 1) return "agingThreshold must be positive";
    const CostWeights& w = c.weights;
    for (double v : {w.eta, w.load, w.direction, w.stops, w.usage, w.distance, w.waiting}) {
        if (v < 0) return "cost weights must not be negative";
    }
    if (c.starvationThreshold < 1) return "starvationThreshold must be positive";
    return {};
}

std::vector<std::string> teacherDeviations(const SimulationConfig& c) {
    std::vector<std::string> out;
    if (c.algorithm != AlgorithmId::Teacher)
        out.push_back(std::string("algorithm: ") + algorithmName(c.algorithm));
    // "Custom" by itself changes nothing: its values are compared key by key below.
    if (c.scenario != ScenarioId::Normal && c.scenario != ScenarioId::Custom)
        out.push_back(std::string("scenario: ") + scenarioName(c.scenario));
    SimulationConfig reference = classicConfig(c.seed);
    reference.algorithm = c.algorithm;
    for (const std::string& key : configKeys()) {
        // Seed, cost weights ("wEta"...) and statistics thresholds do not change
        // the building rules. "weight2F"... (destination weights) do.
        const bool costWeight = key[0] == 'w' && key.rfind("weight", 0) != 0;
        if (costWeight || key == "seed" || key == "agingThreshold" || key == "starvationThreshold")
            continue;
        const std::string actual = getConfigValue(c, key);
        const std::string expected = getConfigValue(reference, key);
        if (actual != expected) out.push_back(key + "=" + actual + " (rule: " + expected + ")");
    }
    return out;
}

std::vector<std::string> configKeys() {
    std::vector<std::string> keys;
    SimulationConfig c;
    visitFields(c, [&](const char* name, auto&) { keys.emplace_back(name); });
    return keys;
}

std::string getConfigValue(const SimulationConfig& config, const std::string& key) {
    std::string result;
    visitFields(config, [&](const char* name, const auto& field) {
        if (key == name) {
            std::ostringstream os;
            os.precision(17);
            os << field;
            result = os.str();
        }
    });
    return result;
}

bool setConfigValue(SimulationConfig& config, const std::string& key, const std::string& value) {
    bool ok = false;
    visitFields(config, [&](const char* name, auto& field) {
        if (key == name) ok = parseInto(value, field);
    });
    return ok;
}

}  // namespace elevate
