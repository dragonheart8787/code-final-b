// Textbook schedulers: FCFS, Nearest Elevator, SCAN and LOOK.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <tuple>
#include <vector>

#include "elevate/simulation/simulation.hpp"
#include "strategies.hpp"

namespace elevate {

namespace {

Tick requestTick(const Simulation& sim, int floor) {
    return sim.passenger(sim.queue(floor).front()).waitStartTick;
}

// Serve calls strictly in the order they were made; one hall call per car.
class FcfsStrategy final : public IDispatchStrategy {
public:
    AlgorithmId id() const override { return AlgorithmId::Fcfs; }

    void assign(const Simulation& sim, Assignments& hall) override {
        std::vector<std::pair<Tick, int>> waiting;
        std::array<bool, kMaxElevators> busy{};
        for (int f = 0; f < kFloors; ++f) {
            if (hall[f] >= 0) {
                busy[hall[f]] = true;
            } else if (!sim.queue(f).empty()) {
                waiting.emplace_back(requestTick(sim, f), f);
            }
        }
        std::sort(waiting.begin(), waiting.end());
        for (const auto& call : waiting) {
            const int floor = call.second;
            int best = -1;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || !e.hasSpace() || busy[e.id]) continue;
                if (best < 0 ||
                    std::abs(e.floor - floor) < std::abs(sim.elevator(best).floor - floor)) {
                    best = e.id;
                }
            }
            if (best < 0) break;  // younger calls must not overtake the older one
            hall[floor] = best;
            busy[best] = true;
        }
    }

    bool stopsOpportunistically(const Simulation&, int, int) const override { return false; }

    Direction nextDirection(const Simulation& sim, int car) const override {
        const Elevator& e = sim.elevator(car);
        Tick oldest = -1;
        int target = e.floor;
        auto consider = [&](Tick when, int floor) {
            if (oldest < 0 || when < oldest) {
                oldest = when;
                target = floor;
            }
        };
        for (int slot : e.onboard) {
            consider(sim.passenger(slot).boardingTick, sim.passenger(slot).destination);
        }
        if (e.hasSpace()) {
            for (int f = 0; f < kFloors; ++f) {
                if (sim.hallAssignee(f) == car && !sim.queue(f).empty()) {
                    consider(requestTick(sim, f), f);
                }
            }
        }
        return toward(e.floor, target);
    }
};

// Closest car that has room; idle or lightly loaded cars win ties.
class NearestStrategy final : public IDispatchStrategy {
public:
    AlgorithmId id() const override { return AlgorithmId::Nearest; }

    void assign(const Simulation& sim, Assignments& hall) override {
        for (int floor = 0; floor < kFloors; ++floor) {
            if (hall[floor] >= 0 || sim.queue(floor).empty()) continue;
            int best = -1;
            std::tuple<int, int, int> bestKey;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || !e.hasSpace()) continue;
                const int moving = e.state == ElevatorState::Idle ? 0 : 1;
                const auto key = std::make_tuple(std::abs(e.floor - floor), moving, e.id);
                if (best < 0 || key < bestKey) {
                    best = e.id;
                    bestKey = key;
                }
            }
            hall[floor] = best;
        }
    }
};

// SCAN / LOOK: calls go to the car that reaches them first along its sweep.
class SweepStrategy final : public IDispatchStrategy {
public:
    explicit SweepStrategy(AlgorithmId id) : id_(id) {}
    AlgorithmId id() const override { return id_; }

    void assign(const Simulation& sim, Assignments& hall) override {
        const bool toEnds = id_ == AlgorithmId::Scan;
        for (int floor = 0; floor < kFloors; ++floor) {
            if (hall[floor] >= 0 || sim.queue(floor).empty()) continue;
            int best = -1;
            int bestEta = 0;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || !e.hasSpace()) continue;
                const int eta = estimateArrival(sim, e.id, floor, toEnds);
                if (best < 0 || eta < bestEta) {
                    best = e.id;
                    bestEta = eta;
                }
            }
            hall[floor] = best;
        }
    }

    Direction nextDirection(const Simulation& sim, int car) const override {
        const Elevator& e = sim.elevator(car);
        const FloorMask targets = targetMask(sim, car);
        return id_ == AlgorithmId::Scan ? scanDirection(e.floor, e.direction, targets)
                                        : lookDirection(e.floor, e.direction, targets);
    }

private:
    AlgorithmId id_;
};

}  // namespace

std::unique_ptr<IDispatchStrategy> makeFcfsStrategy() { return std::make_unique<FcfsStrategy>(); }
std::unique_ptr<IDispatchStrategy> makeNearestStrategy() {
    return std::make_unique<NearestStrategy>();
}
std::unique_ptr<IDispatchStrategy> makeSweepStrategy(AlgorithmId scanOrLook) {
    return std::make_unique<SweepStrategy>(scanOrLook);
}

}  // namespace elevate
