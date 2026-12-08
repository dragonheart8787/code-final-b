// Central controller: owns the hall call assignments and the active strategy.
// Exactly one car is responsible for a floor, which prevents duplicate dispatch.
#pragma once

#include <memory>

#include "elevate/dispatcher/strategy.hpp"

namespace elevate {

class Simulation;

struct RouteDecision {
    Direction direction = Direction::None;
    bool hasWork = false;       // the car has a car call or an assigned hall call
    bool repositioning = false; // moving without any request (predictive parking)
};

class CentralController {
public:
    explicit CentralController(AlgorithmId algorithm);

    void setAlgorithm(AlgorithmId algorithm);  // all calls are redistributed
    const IDispatchStrategy& strategy() const { return *strategy_; }

    int assignee(int floor) const { return hall_[floor]; }
    const Assignments& assignments() const { return hall_; }

    // Drop calls that are served or cannot be served, then let the strategy assign.
    void dispatch(const Simulation& sim);
    // Where should a standing car go now?
    RouteDecision route(const Simulation& sim, int car) const;

    void releaseCar(int car);    // car failed: its calls must be reassigned
    void releaseFloor(int floor);

private:
    std::unique_ptr<IDispatchStrategy> strategy_;
    Assignments hall_{};
};

}  // namespace elevate
