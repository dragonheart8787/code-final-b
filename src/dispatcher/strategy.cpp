// Default behaviour and route helpers shared by the strategies.
#include "elevate/dispatcher/strategy.hpp"

#include <algorithm>
#include <cstdlib>

#include "elevate/simulation/simulation.hpp"

namespace elevate {

namespace {

constexpr FloorMask kAllFloors = (FloorMask{1} << kFloors) - 1;

FloorMask above(int floor) { return kAllFloors & ~((FloorMask{2} << floor) - 1); }
FloorMask below(int floor) { return (FloorMask{1} << floor) - 1; }

int highest(FloorMask mask, int fallback) {
    for (int f = kFloors - 1; f >= 0; --f) {
        if (mask & floorBit(f)) return f;
    }
    return fallback;
}

int lowest(FloorMask mask, int fallback) {
    for (int f = 0; f < kFloors; ++f) {
        if (mask & floorBit(f)) return f;
    }
    return fallback;
}

int countBetween(FloorMask mask, int low, int high) {  // floors strictly between
    int n = 0;
    for (int f = low + 1; f < high; ++f) n += (mask & floorBit(f)) ? 1 : 0;
    return n;
}

int nearestTarget(int floor, FloorMask targets) {
    for (int d = 1; d < kFloors; ++d) {
        if (floor + d < kFloors && (targets & floorBit(floor + d))) return floor + d;
        if (floor - d >= 0 && (targets & floorBit(floor - d))) return floor - d;
    }
    return floor;
}

}  // namespace

bool IDispatchStrategy::allowsBoarding(const Simulation&, int, int, bool) const { return true; }
bool IDispatchStrategy::stopsOpportunistically(const Simulation&, int, int) const { return true; }
int IDispatchStrategy::parkingFloor(const Simulation&, int) const { return -1; }

Direction IDispatchStrategy::nextDirection(const Simulation& sim, int car) const {
    const Elevator& e = sim.elevator(car);
    return lookDirection(e.floor, e.direction, targetMask(sim, car));
}

FloorMask carCallMask(const Simulation& sim, int car) {
    FloorMask mask = 0;
    for (int slot : sim.elevator(car).onboard) mask |= floorBit(sim.passenger(slot).destination);
    return mask;
}

FloorMask targetMask(const Simulation& sim, int car) {
    const Elevator& e = sim.elevator(car);
    FloorMask mask = carCallMask(sim, car);
    if (e.hasSpace()) {
        for (int f = 0; f < kFloors; ++f) {
            if (sim.hallAssignee(f) == car) mask |= floorBit(f);
        }
    }
    return mask;
}

Direction toward(int from, int to) {
    if (to > from) return Direction::Up;
    if (to < from) return Direction::Down;
    return Direction::None;
}

Direction lookDirection(int floor, Direction current, FloorMask targets) {
    const bool up = (targets & above(floor)) != 0;
    const bool down = (targets & below(floor)) != 0;
    if (current == Direction::Up && up) return Direction::Up;
    if (current == Direction::Down && down) return Direction::Down;
    if (up && down) return toward(floor, nearestTarget(floor, targets));
    if (up) return Direction::Up;
    if (down) return Direction::Down;
    return Direction::None;
}

Direction scanDirection(int floor, Direction current, FloorMask targets) {
    if ((targets & ~floorBit(floor)) == 0) return Direction::None;
    if (current == Direction::Up) return floor < kFloors - 1 ? Direction::Up : Direction::Down;
    if (current == Direction::Down) return floor > 0 ? Direction::Down : Direction::Up;
    return toward(floor, nearestTarget(floor, targets));
}

int estimateArrival(const Simulation& sim, int car, int floor, bool sweepToEnds) {
    const Elevator& e = sim.elevator(car);
    const int perFloor = sim.config().building.ticksPerFloor;
    const int perStop = sim.config().building.minDoorTicks + 1;
    const FloorMask targets = targetMask(sim, car) & ~floorBit(floor);

    // A car between floors is committed to reaching the next one first.
    int position = e.floor;
    int base = e.doorRemaining;
    if (e.betweenFloors()) {
        position += e.direction == Direction::Up ? 1 : -1;
        base = e.moveRemaining;
    }

    int distance = std::abs(floor - position);
    int stops = countBetween(targets, std::min(floor, position), std::max(floor, position));
    if (e.direction == Direction::Up && floor < position) {
        const int turn = sweepToEnds ? kFloors - 1
                                     : std::max(position, highest(targets, position));
        distance = (turn - position) + (turn - floor);
        stops = countBetween(targets, position, turn + 1) + countBetween(targets, floor, position);
    } else if (e.direction == Direction::Down && floor > position) {
        const int turn = sweepToEnds ? 0 : std::min(position, lowest(targets, position));
        distance = (position - turn) + (floor - turn);
        stops = countBetween(targets, turn - 1, position) + countBetween(targets, position, floor);
    }
    return base + distance * perFloor + stops * perStop;
}

}  // namespace elevate
