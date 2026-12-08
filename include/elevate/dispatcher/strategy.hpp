// Interface between the central controller and a dispatch algorithm.
#pragma once

#include <array>
#include <memory>

#include "elevate/core/config.hpp"
#include "elevate/core/types.hpp"

namespace elevate {

class Simulation;

// hallAssignee[f] = id of the car responsible for the waiting call on floor f, or -1.
using Assignments = std::array<int, kFloors>;

class IDispatchStrategy {
public:
    virtual ~IDispatchStrategy() = default;

    virtual AlgorithmId id() const = 0;

    // Give every waiting floor a responsible car (called once per tick).
    virtual void assign(const Simulation& sim, Assignments& hall) = 0;

    // May people waiting on `floor` enter car `car` when it stands there?
    // `unloading`: the doors are opening right now because somebody leaves here.
    virtual bool allowsBoarding(const Simulation& sim, int car, int floor, bool unloading) const;

    // Does a car stop for waiting people on a floor that is not assigned to it?
    virtual bool stopsOpportunistically(const Simulation& sim, int car, int floor) const;

    // Direction a standing car should take now; None = stay.
    virtual Direction nextDirection(const Simulation& sim, int car) const;

    // Where an idle car with no request should wait; -1 = where it is.
    virtual int parkingFloor(const Simulation& sim, int car) const;
};

std::unique_ptr<IDispatchStrategy> makeStrategy(AlgorithmId id);

// Shared route helpers -------------------------------------------------------

// Floors passengers inside the car asked for.
FloorMask carCallMask(const Simulation& sim, int car);
// Car calls plus the hall calls assigned to the car (ignored while it is full).
FloorMask targetMask(const Simulation& sim, int car);
// Collective control: keep going while there is work ahead, then reverse.
Direction lookDirection(int floor, Direction current, FloorMask targets);
// Like LOOK but always sweeps to the end of the building before reversing.
Direction scanDirection(int floor, Direction current, FloorMask targets);
Direction toward(int from, int to);
// Estimated ticks until the car could open its doors on `floor`.
int estimateArrival(const Simulation& sim, int car, int floor, bool sweepToEnds);

}  // namespace elevate
