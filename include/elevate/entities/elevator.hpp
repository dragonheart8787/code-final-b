#pragma once

#include <vector>

#include "elevate/core/types.hpp"

namespace elevate {

struct Elevator {
    int id = 0;
    int floor = kLobby;  // last floor reached
    Direction direction = Direction::None;
    ElevatorState state = ElevatorState::Idle;
    int capacity = 10;
    std::vector<int> onboard;  // passenger slots

    int moveRemaining = 0;  // ticks until the next floor, 0 when standing
    int doorRemaining = 0;  // ticks until the doors close
    int doorElapsed = 0;
    int doorTransfers = 0;  // people in + out during the current stop

    // Cumulative statistics.
    long long totalDistance = 0;       // floors travelled
    long long emptyDistance = 0;       // floors travelled without passengers
    long long repositionDistance = 0;  // floors travelled with no request at all
    long long totalUsage = 0;          // sum of (load + 3) per floor travelled
    long long completedTrips = 0;
    long long idleTicks = 0;
    long long movingTicks = 0;
    long long doorOpenTicks = 0;
    long long outOfServiceTicks = 0;
    long long doorOperations = 0;
    long long loadTickSum = 0;  // sum over ticks of passengers on board
    Tick recoverAtTick = 0;     // scheduled recovery, 0 = manual only
    bool repositioning = false; // current movement serves no request

    int load() const { return static_cast<int>(onboard.size()); }
    bool inService() const { return state != ElevatorState::OutOfService; }
    bool hasSpace() const { return load() < capacity; }
    bool betweenFloors() const { return moveRemaining > 0; }
};

}  // namespace elevate
