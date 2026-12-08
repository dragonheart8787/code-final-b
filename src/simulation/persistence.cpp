#include "elevate/simulation/persistence.hpp"

#include <fstream>
#include <sstream>
#include <vector>

namespace elevate {

namespace {
const char* const kMagic = "ELEVATE-SAVE 1";
constexpr Tick kMaxTicks = 10000000;  // refuse absurd files instead of looping for hours
constexpr std::size_t kMaxActions = 100000;
}  // namespace

bool saveSimulation(const Simulation& sim, std::ostream& out, std::string& error) {
    if (!sim.replayable()) {
        error = "this run was modified by test helpers and cannot be saved";
        return false;
    }
    if (sim.tick() > kMaxTicks) {
        error = "run is too long to be saved";
        return false;
    }
    const SimulationConfig& c = sim.initialConfig();
    out << kMagic << '\n';
    out << "scenario " << scenarioKey(c.scenario) << '\n';
    out << "algorithm " << algorithmKey(c.algorithm) << '\n';
    for (const std::string& key : configKeys()) {
        out << "set " << key << ' ' << getConfigValue(c, key) << '\n';
    }
    for (const Intervention& a : sim.interventions()) {
        out << "action " << a.tick << ' ' << static_cast<int>(a.type) << ' ' << a.argument << '\n';
    }
    out << "tick " << sim.tick() << '\n';
    out << "hash " << sim.stateHash() << '\n';
    out << "end\n";
    if (!out) {
        error = "write failed";
        return false;
    }
    return true;
}

bool saveSimulationFile(const Simulation& sim, const std::string& path, std::string& error) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot open " + path;
        return false;
    }
    return saveSimulation(sim, out, error);
}

std::unique_ptr<Simulation> loadSimulation(std::istream& in, std::string& error) {
    std::string line;
    auto readLine = [&]() {
        if (!std::getline(in, line)) return false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return true;
    };
    if (!readLine() || line != kMagic) {
        error = "not an Elevate save file";
        return nullptr;
    }

    SimulationConfig config;
    // Files written before lobbyBoardingRule existed have no such line; they were
    // produced with this behaviour. Newer files always state the rule.
    config.lobbyBoardingRule = LobbyBoardingRule::DesignatedOnly;
    std::vector<Intervention> actions;
    Tick tick = -1;
    std::uint64_t hash = 0;
    bool complete = false;
    bool hasHash = false;
    while (!complete && readLine()) {
        std::istringstream words(line);
        std::string word;
        words >> word;
        bool ok = true;
        if (word == "scenario") {
            std::string key;
            ok = static_cast<bool>(words >> key) && parseScenario(key, config.scenario);
        } else if (word == "algorithm") {
            std::string key;
            ok = static_cast<bool>(words >> key) && parseAlgorithm(key, config.algorithm);
        } else if (word == "set") {
            std::string key, value;
            ok = static_cast<bool>(words >> key >> value) && setConfigValue(config, key, value);
        } else if (word == "action") {
            Intervention a;
            int type = -1;
            ok = static_cast<bool>(words >> a.tick >> type >> a.argument) && a.tick >= 0 &&
                 type >= 0 && type < kInterventionTypeCount &&
                 (actions.empty() || actions.back().tick <= a.tick) && actions.size() < kMaxActions;
            if (ok) {
                a.type = static_cast<InterventionType>(type);
                actions.push_back(a);
            }
        } else if (word == "tick") {
            ok = static_cast<bool>(words >> tick) && tick >= 0 && tick <= kMaxTicks;
        } else if (word == "hash") {
            hasHash = static_cast<bool>(words >> hash);
            ok = hasHash;
        } else if (word == "end") {
            complete = true;
        } else {
            ok = false;
        }
        if (!ok) {
            error = "malformed line: " + line;
            return nullptr;
        }
    }
    if (!complete || tick < 0 || !hasHash) {
        error = "save file is truncated";
        return nullptr;
    }
    const std::string problem = validateConfig(config);
    if (!problem.empty()) {
        error = "invalid configuration: " + problem;
        return nullptr;
    }

    auto sim = std::make_unique<Simulation>(config);
    std::size_t next = 0;
    while (true) {
        while (next < actions.size() && actions[next].tick == sim->tick()) {
            sim->apply(actions[next++]);
        }
        if (sim->tick() >= tick) break;
        sim->step();
    }
    if (next != actions.size() || sim->stateHash() != hash) {
        error = "replay does not match the saved state (different program version?)";
        return nullptr;
    }
    return sim;
}

std::unique_ptr<Simulation> loadSimulationFile(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open " + path;
        return nullptr;
    }
    return loadSimulation(in, error);
}

}  // namespace elevate
