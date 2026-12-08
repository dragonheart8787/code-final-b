// System invariants (checked every tick unless disabled) and a state hash used
// to prove that two runs are identical.
#include <algorithm>
#include <string>
#include <vector>

#include "elevate/simulation/simulation.hpp"

namespace elevate {

std::string Simulation::checkInvariants() const {
    if (active_ > config_.building.populationCap) return "population cap exceeded";

    std::vector<int> seen(pool_.size(), 0);
    int stayingFound = 0;
    std::array<int, kFloors> stayingPerFloor{};

    for (int f = 0; f < kFloors; ++f) {
        for (int slot : queues_[f]) {
            const Passenger& p = pool_[slot];
            ++seen[slot];
            if (p.state != PassengerState::Waiting) return "queued passenger is not WAITING";
            if (p.floor != f) return "queued passenger is on another floor";
            if (!isFloor(p.destination) || p.destination == f) return "invalid destination";
            if (p.waitStartTick > tick_) return "negative waiting time";
        }
    }
    for (const Elevator& e : elevators_) {
        if (!isFloor(e.floor)) return "elevator left the building";
        if (e.load() > e.capacity) return "elevator over capacity";
        if (e.moveRemaining < 0 || e.doorRemaining < 0) return "negative timer";
        if (e.moveRemaining > 0 && e.doorRemaining > 0) return "moving with open doors";
        const bool moving =
            e.state == ElevatorState::MovingUp || e.state == ElevatorState::MovingDown;
        if (e.moveRemaining > 0 && !moving) return "movement timer without MOVING state";
        if (e.state == ElevatorState::OutOfService && e.load() > 0)
            return "passengers inside an out of service car";
        for (int slot : e.onboard) {
            const Passenger& p = pool_[slot];
            ++seen[slot];
            if (p.state != PassengerState::InElevator && p.state != PassengerState::Boarding)
                return "rider is not IN_ELEVATOR";
            if (p.elevator != e.id) return "rider belongs to another elevator";
            if (!isFloor(p.destination)) return "invalid destination";
        }
    }

    // A sorted vector instead of std::set: one allocation per check, not one per person.
    std::vector<std::uint64_t> ids;
    ids.reserve(pool_.size());
    int live = 0;
    for (std::size_t slot = 0; slot < pool_.size(); ++slot) {
        const Passenger& p = pool_[slot];
        if (p.state == PassengerState::Exited) {
            if (seen[slot] != 0) return "exited passenger still referenced";
            continue;
        }
        ++live;
        ids.push_back(p.id);
        if (p.totalWaitingTime < 0 || p.totalTravelTime < 0) return "negative accumulated time";
        if (p.state == PassengerState::Staying) {
            ++stayingFound;
            ++stayingPerFloor[p.floor];
            if (seen[slot] != 0) return "staying passenger also queued or riding";
        } else if (seen[slot] != 1) {
            return "passenger must be in exactly one queue or elevator";
        }
    }
    std::sort(ids.begin(), ids.end());
    if (std::adjacent_find(ids.begin(), ids.end()) != ids.end()) return "duplicate passenger id";
    if (live != active_) return "active passenger count mismatch";
    if (stayingFound != stayingTotal() || stayingPerFloor != staying_)
        return "staying count mismatch";
    if (stats_.spawned != active_ + stats_.exited + stats_.removed)
        return "passengers appeared or disappeared";
    for (int f = 0; f < kFloors; ++f) {
        const int car = hallAssignee(f);
        if (car >= static_cast<int>(elevators_.size())) return "unknown assignee";
        if (car >= 0 && !elevators_[car].inService()) return "call assigned to broken car";
    }
    return {};
}

std::uint64_t Simulation::stateHash() const {
    std::uint64_t h = splitmix64(static_cast<std::uint64_t>(tick_));
    auto add = [&h](long long v) { h = splitmix64(h ^ static_cast<std::uint64_t>(v)); };
    for (const Elevator& e : elevators_) {
        add(e.floor);
        add(static_cast<int>(e.state));
        add(static_cast<int>(e.direction));
        add(e.moveRemaining);
        add(e.doorRemaining);
        add(e.totalUsage);
        add(e.totalDistance);
        add(e.load());
        for (int slot : e.onboard) add(static_cast<long long>(pool_[slot].id));
    }
    for (int f = 0; f < kFloors; ++f) {
        add(staying_[f]);
        add(hallAssignee(f));
        for (int slot : queues_[f]) {
            add(static_cast<long long>(pool_[slot].id));
            add(pool_[slot].destination);
            add(pool_[slot].waitStartTick);
        }
    }
    for (const Passenger& p : pool_) {
        if (p.state != PassengerState::Staying) continue;
        add(static_cast<long long>(p.id));
        add(p.floor);
        add(p.stayUntilTick);
    }
    add(stats_.spawned);
    add(stats_.exited);
    add(stats_.rejected);
    add(stats_.completedTrips);
    add(stats_.waits.sum());
    add(stats_.travels.sum());
    return h;
}

}  // namespace elevate
