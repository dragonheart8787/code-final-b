// Save / load. A save file stores the initial configuration, the user actions and
// the tick reached; loading replays them and verifies the resulting state hash.
#pragma once

#include <iosfwd>
#include <memory>
#include <string>

#include "elevate/simulation/simulation.hpp"

namespace elevate {

bool saveSimulation(const Simulation& sim, std::ostream& out, std::string& error);
bool saveSimulationFile(const Simulation& sim, const std::string& path, std::string& error);

// Returns nullptr and sets `error` on malformed or inconsistent input.
std::unique_ptr<Simulation> loadSimulation(std::istream& in, std::string& error);
std::unique_ptr<Simulation> loadSimulationFile(const std::string& path, std::string& error);

}  // namespace elevate
