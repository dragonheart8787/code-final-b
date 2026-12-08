#pragma once

#include <cstdint>

#include "elevate/core/types.hpp"

namespace elevate {

struct Passenger {
    std::uint64_t id = 0;
    std::uint64_t itineraryKey = 0;  // fixes every future stay / destination decision
    int floor = kLobby;              // current floor (boarding floor while riding)
    int destination = kLobby;
    PassengerState state = PassengerState::Exited;
    Tick arrivalTick = 0;            // entered the system
    Tick waitStartTick = 0;          // start of the current / last waiting event
    Tick boardingTick = -1;
    Tick destinationArrivalTick = -1;
    Tick stayUntilTick = 0;
    Tick totalWaitingTime = 0;       // finished waiting events only
    Tick totalTravelTime = 0;
    int elevator = -1;               // car carrying the passenger, -1 otherwise
    int completedTrips = 0;
    int waitEvents = 0;              // finished waiting events

    Tick remainingStayTime(Tick now) const {
        return state == PassengerState::Staying && stayUntilTick > now ? stayUntilTick - now : 0;
    }
};

}  // namespace elevate
