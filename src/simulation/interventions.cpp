// User interventions and failure handling. Every public action keeps the
// passenger bookkeeping consistent and is recorded for replay and labelling.
#include <algorithm>

#include "elevate/simulation/simulation.hpp"

namespace elevate {

void Simulation::record(InterventionType type, int argument) {
    interventions_.push_back({tick_, type, argument});
}

bool Simulation::hasManualIntervention() const {
    if (!replayable_) return true;
    return std::any_of(interventions_.begin(), interventions_.end(), [](const Intervention& a) {
        return a.type != InterventionType::StopArrivals;
    });
}

int Simulation::manualDestination(int floor, std::uint64_t key) const {
    Draw draw(mixKey(key, stream::kDecision));
    if (floor == kLobby) return chooseDestination(draw);
    if (draw.percent(config_.traffic.returnPercent)) return kLobby;
    const bool excludesOne = floor <= kSecondaryTopFloor;
    int destination = draw.range(1, excludesOne ? kSecondaryTopFloor - 1 : kSecondaryTopFloor);
    if (excludesOne && destination >= floor) ++destination;
    return destination;
}

bool Simulation::addPassenger(int floor) {
    if (!isFloor(floor)) return false;
    record(InterventionType::AddPassenger, floor);
    // Manual people have their own key space: they never change external demand.
    const std::uint64_t key = mixKey(config_.seed, stream::kManual, 0, ++manualCounter_);
    ++stats_.offered;  // keeps offered == admitted + rejected
    if (active_ >= config_.building.populationCap) {
        ++stats_.rejected;
        emit(EventType::Reject, floor);
        return false;
    }
    const int slot = allocate(key);
    emit(EventType::ManualAdd, floor, -1, pool_[slot].id);
    startWaiting(slot, floor, manualDestination(floor, key));
    return true;
}

bool Simulation::removePassenger() {
    record(InterventionType::RemovePassenger);
    // Newest waiting person first, then newest staying, then newest riding.
    int best = -1;
    auto priority = [](PassengerState s) {
        if (s == PassengerState::Waiting) return 2;
        if (s == PassengerState::Staying) return 1;
        return 0;
    };
    for (int slot = 0; slot < static_cast<int>(pool_.size()); ++slot) {
        const Passenger& p = pool_[slot];
        if (p.state == PassengerState::Exited) continue;
        if (best < 0 || priority(p.state) > priority(pool_[best].state) ||
            (priority(p.state) == priority(pool_[best].state) && p.id > pool_[best].id)) {
            best = slot;
        }
    }
    if (best < 0) return false;

    Passenger& p = pool_[best];
    emit(EventType::ManualRemove, p.floor, p.elevator, p.id);
    if (p.state == PassengerState::Waiting) {
        auto& queue = queues_[p.floor];
        queue.erase(std::remove(queue.begin(), queue.end(), best), queue.end());
        if (queue.empty()) controller_.releaseFloor(p.floor);
    } else if (p.state == PassengerState::Staying) {
        --staying_[p.floor];
    } else {
        auto& onboard = elevators_[p.elevator].onboard;
        onboard.erase(std::remove(onboard.begin(), onboard.end(), best), onboard.end());
    }
    ++stats_.removed;
    release(best);
    return true;
}

void Simulation::recallElevators() {
    record(InterventionType::RecallElevators);
    for (Elevator& e : elevators_) {
        e.floor = kLobby;
        e.moveRemaining = 0;
        e.doorRemaining = 0;
        e.direction = Direction::None;
        e.repositioning = false;
        if (e.inService()) e.state = ElevatorState::Idle;
        // Riders stay inside; those bound for 1F leave on the next tick.
        for (int slot : e.onboard) pool_[slot].state = PassengerState::InElevator;
    }
    emit(EventType::Recall, kLobby);
}

void Simulation::failCar(int car, Tick recoverAt) {
    Elevator& e = elevators_[car];
    // The car stops at the last floor it reached and lets everybody out safely.
    // Riders already at their destination arrive; the others queue again there.
    std::vector<int> riders;
    riders.swap(e.onboard);
    e.state = ElevatorState::OutOfService;
    e.direction = Direction::None;
    e.moveRemaining = 0;
    e.doorRemaining = 0;
    e.repositioning = false;
    e.recoverAtTick = recoverAt;
    ++stats_.failures;
    emit(EventType::Failure, e.floor, car);
    for (int slot : riders) {
        Passenger& p = pool_[slot];
        if (p.destination == e.floor) {
            arriveAtDestination(slot, car);
        } else {
            p.totalTravelTime += tick_ - p.boardingTick;
            ++stats_.transfers;
            emit(EventType::Transfer, e.floor, car, p.id);
            startWaiting(slot, e.floor, p.destination);
        }
    }
    controller_.releaseCar(car);
}

void Simulation::recoverCar(int car) {
    Elevator& e = elevators_[car];
    e.state = ElevatorState::Idle;
    e.recoverAtTick = 0;
    emit(EventType::Recover, e.floor, car);
}

bool Simulation::failElevator(int car) {
    if (car < 0 || car >= static_cast<int>(elevators_.size()) || !elevators_[car].inService())
        return false;
    record(InterventionType::FailElevator, car);
    failCar(car, 0);
    return true;
}

bool Simulation::recoverElevator(int car) {
    if (car < 0 || car >= static_cast<int>(elevators_.size()) || elevators_[car].inService())
        return false;
    record(InterventionType::RecoverElevator, car);
    recoverCar(car);
    return true;
}

void Simulation::setAlgorithm(AlgorithmId id) {
    record(InterventionType::SetAlgorithm, static_cast<int>(id));
    config_.algorithm = id;
    controller_.setAlgorithm(id);  // the new strategy redistributes every waiting call
    emit(EventType::AlgorithmChange);
}

void Simulation::setScenario(ScenarioId id) {
    record(InterventionType::SetScenario, static_cast<int>(id));
    config_.scenario = id;
    config_.traffic = id == initialConfig_.scenario ? initialConfig_.traffic : trafficFor(id);
    emit(EventType::ScenarioChange);
}

void Simulation::stopArrivals() {
    record(InterventionType::StopArrivals);
    arrivalsEnabled_ = false;
}

bool Simulation::apply(const Intervention& action) {
    const int arg = action.argument;
    switch (action.type) {
        case InterventionType::AddPassenger: addPassenger(arg); return true;
        case InterventionType::RemovePassenger: removePassenger(); return true;
        case InterventionType::RecallElevators: recallElevators(); return true;
        case InterventionType::FailElevator: return failElevator(arg);
        case InterventionType::RecoverElevator: return recoverElevator(arg);
        case InterventionType::SetAlgorithm:
            if (arg < 0 || arg >= kAlgorithmCount) return false;
            setAlgorithm(static_cast<AlgorithmId>(arg));
            return true;
        case InterventionType::SetScenario:
            if (arg < 0 || arg >= kScenarioCount) return false;
            setScenario(static_cast<ScenarioId>(arg));
            return true;
        case InterventionType::StopArrivals: stopArrivals(); return true;
    }
    return false;
}

// -- test helpers ------------------------------------------------------------

int Simulation::injectPassenger(int floor, int destination) {
    if (!isFloor(floor) || !isFloor(destination) || floor == destination ||
        active_ >= config_.building.populationCap) {
        return -1;
    }
    replayable_ = false;
    const std::uint64_t key = mixKey(config_.seed, stream::kManual, 1, ++manualCounter_);
    const int slot = allocate(key);
    ++stats_.offered;
    startWaiting(slot, floor, destination);
    return slot;
}

void Simulation::placeElevator(int car, int floor) {
    replayable_ = false;
    elevators_.at(car).floor = floor;
    elevators_.at(car).moveRemaining = 0;
}

void Simulation::setElevatorUsage(int car, long long usage) {
    replayable_ = false;
    elevators_.at(car).totalUsage = usage;
}

}  // namespace elevate
