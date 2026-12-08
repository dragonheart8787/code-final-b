#pragma once

#include "elevate/simulation/simulation.hpp"

namespace helpers {

// Assignment rules with no random arrivals: tests place every passenger.
inline elevate::SimulationConfig quiet(
    elevate::AlgorithmId algorithm = elevate::AlgorithmId::Teacher, std::uint64_t seed = 1) {
    elevate::SimulationConfig c = elevate::classicConfig(seed);
    c.algorithm = algorithm;
    c.traffic.arrivalsMin = 0;
    c.traffic.arrivalsMax = 0;
    return c;
}

inline std::vector<elevate::Event> recordEvents(elevate::Simulation& sim, elevate::Tick ticks) {
    std::vector<elevate::Event> events;
    sim.setEventSink([&events](const elevate::Event& e) { events.push_back(e); });
    sim.run(ticks);
    sim.setEventSink(nullptr);
    return events;
}

inline int countEvents(const std::vector<elevate::Event>& events, elevate::EventType type) {
    int n = 0;
    for (const auto& e : events) n += e.type == type ? 1 : 0;
    return n;
}

}  // namespace helpers
