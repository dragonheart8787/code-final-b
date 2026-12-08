#include "elevate/dispatcher/controller.hpp"

#include "elevate/simulation/simulation.hpp"

namespace elevate {

CentralController::CentralController(AlgorithmId algorithm) : strategy_(makeStrategy(algorithm)) {
    hall_.fill(-1);
}

void CentralController::setAlgorithm(AlgorithmId algorithm) {
    strategy_ = makeStrategy(algorithm);
    hall_.fill(-1);
}

void CentralController::dispatch(const Simulation& sim) {
    for (int f = 0; f < kFloors; ++f) {
        const int car = hall_[f];
        if (car < 0) continue;
        const Elevator& e = sim.elevator(car);
        const bool openHere =
            e.state == ElevatorState::DoorOpen && e.floor == f && !e.betweenFloors();
        // A car keeps its call while its doors are open there, so late arrivals can enter.
        if (!e.inService() || !e.hasSpace() || (sim.queue(f).empty() && !openHere)) hall_[f] = -1;
    }
    strategy_->assign(sim, hall_);
}

RouteDecision CentralController::route(const Simulation& sim, int car) const {
    const Elevator& e = sim.elevator(car);
    RouteDecision decision;
    decision.hasWork = targetMask(sim, car) != 0;
    if (decision.hasWork) {
        decision.direction = strategy_->nextDirection(sim, car);
    } else {
        const int park = strategy_->parkingFloor(sim, car);
        if (isFloor(park) && park != e.floor) {
            decision.direction = toward(e.floor, park);
            decision.repositioning = true;
        }
    }
    if ((decision.direction == Direction::Up && e.floor >= kFloors - 1) ||
        (decision.direction == Direction::Down && e.floor <= 0)) {
        decision.direction = Direction::None;
    }
    if (decision.direction == Direction::None) decision.repositioning = false;
    return decision;
}

void CentralController::releaseCar(int car) {
    for (int& assignee : hall_) {
        if (assignee == car) assignee = -1;
    }
}

void CentralController::releaseFloor(int floor) { hall_[floor] = -1; }

}  // namespace elevate
