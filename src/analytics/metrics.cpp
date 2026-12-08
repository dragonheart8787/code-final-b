#include "elevate/analytics/metrics.hpp"

#include <algorithm>
#include <cmath>

namespace elevate {

Metrics computeMetrics(const Simulation& sim) {
    const Statistics& s = sim.stats();
    Metrics m;
    m.ticks = sim.tick();
    m.offered = s.offered;
    m.admitted = s.spawned;
    m.rejected = s.rejected;
    m.completedTrips = s.completedTrips;
    m.completedPassengers = s.exited;
    m.unfinishedRequests = sim.waitingCount() + sim.ridingCount();

    long long pendingCount = 0;
    long long pendingSum = 0;
    long long pendingStarved = 0;
    Tick pendingMax = 0;
    long long passengers = s.retiredPassengersWithWait;
    long long passengerWait = s.retiredPassengerWaitSum;
    for (int slot : sim.activeSlots()) {
        const Passenger& p = sim.passenger(slot);
        Tick total = p.totalWaitingTime;
        int events = p.waitEvents;
        if (p.state == PassengerState::Waiting) {
            const Tick age = sim.tick() - p.waitStartTick;
            ++pendingCount;
            pendingSum += age;
            pendingMax = std::max(pendingMax, age);
            if (age > sim.config().starvationThreshold) ++pendingStarved;
            total += age;
            ++events;
        }
        if (events > 0) {
            ++passengers;
            passengerWait += total;
        }
    }

    const Histogram& waits = s.waits;
    m.waitEvents = static_cast<long long>(waits.count());
    m.totalWaitingTime = waits.sum() + pendingSum;
    m.meanWait = waits.mean();
    const long long allEvents = m.waitEvents + pendingCount;
    m.meanWaitWithPending =
        allEvents > 0 ? static_cast<double>(m.totalWaitingTime) / allEvents : 0.0;
    m.meanWaitPerPassenger =
        passengers > 0 ? static_cast<double>(passengerWait) / passengers : 0.0;
    m.medianWait = static_cast<double>(waits.percentile(50));
    m.p90Wait = static_cast<double>(waits.percentile(90));
    m.p95Wait = static_cast<double>(waits.percentile(95));
    m.p99Wait = static_cast<double>(waits.percentile(99));
    m.maxWait = static_cast<double>(std::max(waits.max(), pendingMax));
    m.meanTravel = s.travels.mean();

    if (sim.tick() > 0) {
        m.throughput = 100.0 * static_cast<double>(s.completedTrips) / sim.tick();
        m.meanQueue = static_cast<double>(s.queueLengthSum) / sim.tick();
    }

    long long serviceTicks = 0;
    long long busyTicks = 0;
    long long loadTicks = 0;
    for (const Elevator& e : sim.elevators()) {
        serviceTicks += e.idleTicks + e.movingTicks + e.doorOpenTicks;
        busyTicks += e.movingTicks + e.doorOpenTicks;
        loadTicks += e.loadTickSum;
        m.travelDistance += e.totalDistance;
        m.emptyDistance += e.emptyDistance;
        m.repositionDistance += e.repositionDistance;
        m.doorOperations += e.doorOperations;
        m.totalUsage += e.totalUsage;
        m.usagePerCar.push_back(e.totalUsage);
    }
    if (serviceTicks > 0) {
        m.utilization = static_cast<double>(busyTicks) / serviceTicks;
        m.loadFactor = static_cast<double>(loadTicks) /
                       (static_cast<double>(serviceTicks) * sim.config().building.capacity);
    }
    const double mean = static_cast<double>(m.totalUsage) / m.usagePerCar.size();
    if (mean > 0) {
        double squares = 0;
        for (long long u : m.usagePerCar) squares += (u - mean) * (u - mean);
        m.usageImbalance = std::sqrt(squares / m.usagePerCar.size()) / mean;
    }
    m.starvation = s.starvedEvents + pendingStarved;
    m.maxQueue = s.maxQueueLength;
    m.failures = s.failures;
    m.transfers = s.transfers;
    m.intervened = sim.hasManualIntervention();
    return m;
}

std::vector<std::pair<std::string, double>> metricValues(const Metrics& m) {
    auto d = [](long long v) { return static_cast<double>(v); };
    return {
        {"ticks", d(m.ticks)},
        {"offered", d(m.offered)},
        {"admitted", d(m.admitted)},
        {"rejected", d(m.rejected)},
        {"completed_trips", d(m.completedTrips)},
        {"completed_passengers", d(m.completedPassengers)},
        {"unfinished_requests", d(m.unfinishedRequests)},
        {"wait_events", d(m.waitEvents)},
        {"total_waiting_time", d(m.totalWaitingTime)},
        {"mean_wait", m.meanWait},
        {"mean_wait_with_pending", m.meanWaitWithPending},
        {"mean_wait_per_passenger", m.meanWaitPerPassenger},
        {"median_wait", m.medianWait},
        {"p90_wait", m.p90Wait},
        {"p95_wait", m.p95Wait},
        {"p99_wait", m.p99Wait},
        {"max_wait", m.maxWait},
        {"mean_travel", m.meanTravel},
        {"throughput_per_100", m.throughput},
        {"utilization", m.utilization},
        {"load_factor", m.loadFactor},
        {"travel_distance", d(m.travelDistance)},
        {"empty_distance", d(m.emptyDistance)},
        {"reposition_distance", d(m.repositionDistance)},
        {"door_operations", d(m.doorOperations)},
        {"total_usage", d(m.totalUsage)},
        {"usage_imbalance", m.usageImbalance},
        {"starvation", d(m.starvation)},
        {"mean_queue", m.meanQueue},
        {"max_queue", d(m.maxQueue)},
        {"failures", d(m.failures)},
        {"transfers", d(m.transfers)},
    };
}

}  // namespace elevate
