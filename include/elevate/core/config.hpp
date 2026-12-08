// All tunable behaviour lives here so that the assumptions listed in
// docs/ASSUMPTIONS.md can be changed in one place.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "elevate/core/types.hpp"

namespace elevate {

enum class AlgorithmId { Teacher, Fcfs, Nearest, Scan, Look, Cost, Predictive, Adaptive };
constexpr int kAlgorithmCount = 8;

enum class ScenarioId {
    Normal,
    MorningRush,
    EveningRush,
    Lunch,
    Event,
    Low,
    Overload,
    Failure,
    Custom
};
constexpr int kScenarioCount = 9;

const char* algorithmKey(AlgorithmId id);    // "teacher", "fcfs", ...
const char* algorithmName(AlgorithmId id);   // "Teacher Baseline", ...
bool parseAlgorithm(const std::string& key, AlgorithmId& out);
const char* scenarioKey(ScenarioId id);
const char* scenarioName(ScenarioId id);
bool parseScenario(const std::string& key, ScenarioId& out);

// How the Teacher strategy treats 1F (other strategies ignore it).
enum class LobbyBoardingRule {
    // Only the designated car takes people, except that a car which unloads
    // somebody at 1F may also take people at the moment its doors open.
    DesignatedOrUnloading,
    // Only the designated car ever takes people at 1F.
    DesignatedOnly
};
const char* lobbyRuleKey(LobbyBoardingRule rule);  // "designated_or_unloading", ...
bool parseLobbyRule(const std::string& key, LobbyBoardingRule& out);

struct BuildingConfig {
    int elevators = 3;
    int capacity = 10;
    int ticksPerFloor = 2;
    int populationCap = 150;       // simultaneous people (assumption)
    int minDoorTicks = 2;
    int doorTenthsPerPerson = 7;   // 0.7 time units per person, kept integral
};

// The external demand: what the passengers want, independent of the dispatcher.
struct TrafficConfig {
    int arrivalsMin = 0;
    int arrivalsMax = 2;
    int arrivalPercent = 100;  // chance that a tick produces arrivals at all
    std::array<int, kFloors> destinationWeight{0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    int stayMin = 20;
    int stayMax = 100;
    int returnPercent = 80;
    int initialPopulation = 0;  // people already upstairs at tick 0
    int initialStayMin = 1;
    int initialStayMax = 100;
    int burstPeriod = 0;        // every N ticks, burstSize people appear on burstFloor
    int burstSize = 0;
    int burstFloor = 10;
    int failurePeriod = 0;      // every N ticks one car (round robin) fails ...
    int failureDuration = 0;    // ... for this many ticks
    int failurePerMille = 0;    // random failure chance per car per tick (1/1000)
};

// Weights of the multi objective cost function (Cost / Predictive / Adaptive).
struct CostWeights {
    double eta = 1.0;
    double load = 0.5;
    double direction = 0.5;
    double stops = 0.3;
    double usage = 0.2;
    double distance = 0.2;
    double waiting = 1.0;
    int agingThreshold = 90;  // ticks after which a call is served by the fastest car
};

struct SimulationConfig {
    std::uint64_t seed = 1;
    ScenarioId scenario = ScenarioId::Normal;
    AlgorithmId algorithm = AlgorithmId::Teacher;
    LobbyBoardingRule lobbyBoardingRule = LobbyBoardingRule::DesignatedOrUnloading;
    BuildingConfig building;
    TrafficConfig traffic;
    CostWeights weights;
    int starvationThreshold = 150;  // a wait longer than this counts as starvation
};

TrafficConfig trafficFor(ScenarioId id);

// The assignment's configuration: Teacher Baseline on Normal traffic.
SimulationConfig classicConfig(std::uint64_t seed);
SimulationConfig scenarioConfig(ScenarioId scenario, AlgorithmId algorithm, std::uint64_t seed);

// Empty string when valid, otherwise a description of the first problem.
std::string validateConfig(const SimulationConfig& config);

// Human readable list of settings that differ from the assignment's rules.
std::vector<std::string> teacherDeviations(const SimulationConfig& config);

// "key=value" access used by save files, the CLI (--set) and the sandbox editor.
std::vector<std::string> configKeys();
std::string getConfigValue(const SimulationConfig& config, const std::string& key);
bool setConfigValue(SimulationConfig& config, const std::string& key, const std::string& value);

}  // namespace elevate
