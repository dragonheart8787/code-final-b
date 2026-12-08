#include "elevate/analytics/statistics.hpp"

#include <cmath>

namespace elevate {

void Histogram::add(Tick value) {
    if (value < 0) value = 0;
    const auto index = static_cast<std::size_t>(value);
    if (index >= counts_.size()) counts_.resize(index + 1, 0);
    ++counts_[index];
    ++count_;
    sum_ += value;
}

double Histogram::mean() const {
    return count_ == 0 ? 0.0 : static_cast<double>(sum_) / static_cast<double>(count_);
}

Tick Histogram::percentile(double p) const {
    if (count_ == 0) return 0;
    auto rank = static_cast<std::uint64_t>(std::ceil(p / 100.0 * static_cast<double>(count_)));
    if (rank < 1) rank = 1;
    if (rank > count_) rank = count_;
    std::uint64_t seen = 0;
    for (std::size_t v = 0; v < counts_.size(); ++v) {
        seen += counts_[v];
        if (seen >= rank) return static_cast<Tick>(v);
    }
    return max();
}

}  // namespace elevate
