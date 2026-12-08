// A snapshot of every reported quantity, computed from a simulation.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "elevate/simulation/simulation.hpp"

namespace elevate {

struct Metrics {
    Tick ticks = 0;
    long long offered = 0;
    long long admitted = 0;
    long long rejected = 0;
    long long completedTrips = 0;
    long long completedPassengers = 0;  // left the building through 1F
    long long unfinishedRequests = 0;   // still waiting or riding

    long long waitEvents = 0;           // finished waiting events
    long long totalWaitingTime = 0;     // finished + still running waits
    double meanWait = 0;                // per finished waiting event
    double meanWaitWithPending = 0;     // per waiting event, unfinished ones included
    double meanWaitPerPassenger = 0;    // accumulated wait per person
    double medianWait = 0;
    double p90Wait = 0;
    double p95Wait = 0;
    double p99Wait = 0;
    double maxWait = 0;                 // includes people still waiting
    double meanTravel = 0;

    double throughput = 0;              // completed trips per 100 ticks
    double utilization = 0;             // share of in service car time not idle
    double loadFactor = 0;              // mean riders / capacity
    long long travelDistance = 0;
    long long emptyDistance = 0;
    long long repositionDistance = 0;
    long long doorOperations = 0;
    long long totalUsage = 0;
    double usageImbalance = 0;          // coefficient of variation of car usage
    long long starvation = 0;           // waits above the threshold (incl. pending)
    double meanQueue = 0;
    long long maxQueue = 0;
    long long failures = 0;
    long long transfers = 0;
    bool intervened = false;

    std::vector<long long> usagePerCar;
};

Metrics computeMetrics(const Simulation& sim);

// Names and values of the numeric metrics, in a stable order (CSV / JSON).
std::vector<std::pair<std::string, double>> metricValues(const Metrics& m);

}  // namespace elevate
