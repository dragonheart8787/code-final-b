// Incrementally maintained counters. Waiting and travel times are kept as exact
// integer histograms so percentiles stay exact without storing every sample.
#pragma once

#include <cstdint>
#include <vector>

#include "elevate/core/types.hpp"

namespace elevate {

class Histogram {
public:
    void add(Tick value);
    std::uint64_t count() const { return count_; }
    long long sum() const { return sum_; }
    Tick max() const { return count_ == 0 ? 0 : static_cast<Tick>(counts_.size()) - 1; }
    double mean() const;
    Tick percentile(double p) const;  // nearest rank, p in (0, 100]
    const std::vector<std::uint64_t>& counts() const { return counts_; }

private:
    std::vector<std::uint64_t> counts_;
    std::uint64_t count_ = 0;
    long long sum_ = 0;
};

struct Statistics {
    Histogram waits;    // one sample per finished waiting event
    Histogram travels;  // one sample per finished trip

    long long offered = 0;    // people who tried to enter (external demand)
    long long rejected = 0;   // refused because of the population cap
    long long spawned = 0;    // people actually created
    long long exited = 0;     // left through 1F
    long long removed = 0;    // removed by the user
    long long completedTrips = 0;
    long long transfers = 0;  // moved out of a failed car
    long long failures = 0;
    long long starvedEvents = 0;  // finished waits above the starvation threshold

    // Per passenger waiting, accumulated when a passenger leaves the system.
    long long retiredPassengersWithWait = 0;
    long long retiredPassengerWaitSum = 0;

    long long queueLengthSum = 0;
    int maxQueueLength = 0;
};

}  // namespace elevate
