// Statistical demand estimate: an exponential moving average of new hall calls
// per floor. This is plain statistics, not a machine learning model.
#pragma once

#include <array>

#include "elevate/core/types.hpp"

namespace elevate {

class DemandPredictor {
public:
    explicit DemandPredictor(double alpha = 0.02) : alpha_(alpha) {}

    void recordRequest(int floor, int destination) {
        ++pending_[floor];
        if (destination > floor) ++pendingUp_;
        if (destination < floor) ++pendingDown_;
    }

    // Fold the requests of the finished tick into the averages.
    void endTick() {
        for (int f = 0; f < kFloors; ++f) {
            rate_[f] += alpha_ * (static_cast<double>(pending_[f]) - rate_[f]);
            pending_[f] = 0;
        }
        up_ += alpha_ * (static_cast<double>(pendingUp_) - up_);
        down_ += alpha_ * (static_cast<double>(pendingDown_) - down_);
        pendingUp_ = pendingDown_ = 0;
    }

    double rate(int floor) const { return rate_[floor]; }  // expected calls per tick
    double upShare() const { return up_ + down_ > 0 ? up_ / (up_ + down_) : 0.5; }

private:
    double alpha_;
    std::array<double, kFloors> rate_{};
    std::array<int, kFloors> pending_{};
    double up_ = 0;
    double down_ = 0;
    int pendingUp_ = 0;
    int pendingDown_ = 0;
};

}  // namespace elevate
