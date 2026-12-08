// Cost-Based dispatch and its two extensions.
//
//   Cost-Based  normalised multi objective cost + aging
//   Predictive  Cost-Based + idle cars wait where calls are statistically likely
//   Adaptive    Predictive parking in quiet periods + weights chosen by load
//
// None of this is machine learning: the weights are fixed numbers or rules.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

#include "elevate/simulation/simulation.hpp"
#include "strategies.hpp"

namespace elevate {

namespace {

constexpr double kReassignMargin = 0.15;  // hysteresis against flip-flopping
constexpr double kMinParkingRate = 0.005; // calls per tick worth waiting for
constexpr int kBusyQueue = 30;
constexpr int kQuietQueue = 5;

int bitCount(FloorMask m) {
    int n = 0;
    for (; m != 0; m &= m - 1) ++n;
    return n;
}

class CostStrategy final : public IDispatchStrategy {
public:
    explicit CostStrategy(AlgorithmId id) : id_(id) {}
    AlgorithmId id() const override { return id_; }

    void assign(const Simulation& sim, Assignments& hall) override {
        weights_ = effectiveWeights(sim);

        std::vector<std::pair<Tick, int>> calls;  // (waiting since, floor), oldest first
        for (int f = 0; f < kFloors; ++f) {
            if (!sim.queue(f).empty()) {
                calls.emplace_back(sim.passenger(sim.queue(f).front()).waitStartTick, f);
            }
        }
        std::sort(calls.begin(), calls.end());
        if (calls.empty()) return;

        long long minUsage = -1;
        long long maxUsage = 0;
        std::array<FloorMask, kMaxElevators> planned{};
        for (const Elevator& e : sim.elevators()) {
            minUsage = minUsage < 0 ? e.totalUsage : std::min(minUsage, e.totalUsage);
            maxUsage = std::max(maxUsage, e.totalUsage);
            planned[e.id] = carCallMask(sim, e.id);
        }
        for (int f = 0; f < kFloors; ++f) {
            if (hall[f] >= 0) planned[hall[f]] |= floorBit(f);
        }

        for (const auto& call : calls) {
            const int floor = call.second;
            const Tick age = sim.tick() - call.first;
            const int current = hall[floor];
            if (current >= 0) {
                const Elevator& e = sim.elevator(current);
                const bool standingThere = e.floor == floor && !e.betweenFloors();
                // Keep aged calls and calls being served: stability prevents starvation.
                if (standingThere || age >= weights_.agingThreshold) continue;
            }
            int best = -1;
            double bestCost = 0;
            double currentCost = 0;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || !e.hasSpace()) continue;
                double cost;
                if (age >= weights_.agingThreshold) {
                    cost = estimateArrival(sim, e.id, floor, false);  // fastest car wins
                } else {
                    cost = costOf(sim, e, floor, age, planned[e.id], minUsage, maxUsage);
                }
                if (e.id == current) currentCost = cost;
                if (best < 0 || cost < bestCost) {
                    best = e.id;
                    bestCost = cost;
                }
            }
            if (best < 0) continue;
            if (current >= 0 && (best == current || bestCost > currentCost - kReassignMargin))
                continue;
            if (current >= 0) planned[current] &= ~(floorBit(floor) & ~carCallMask(sim, current));
            hall[floor] = best;
            planned[best] |= floorBit(floor);
        }
    }

    Direction nextDirection(const Simulation& sim, int car) const override {
        const Elevator& e = sim.elevator(car);
        // Aging: an empty car goes straight to its longest waiting overdue call.
        // A car with riders keeps collective control so riders cannot starve.
        if (e.load() == 0) {
            int target = -1;
            Tick oldest = 0;
            for (int f = 0; f < kFloors; ++f) {
                if (sim.hallAssignee(f) != car || sim.queue(f).empty()) continue;
                const Tick since = sim.passenger(sim.queue(f).front()).waitStartTick;
                if (sim.tick() - since < weights_.agingThreshold) continue;
                if (target < 0 || since < oldest) {
                    target = f;
                    oldest = since;
                }
            }
            if (target >= 0) return toward(e.floor, target);
        }
        return lookDirection(e.floor, e.direction, targetMask(sim, car));
    }

    int parkingFloor(const Simulation& sim, int car) const override {
        if (id_ == AlgorithmId::Cost) return -1;
        if (id_ == AlgorithmId::Adaptive && sim.waitingCount() >= kQuietQueue) return -1;

        std::vector<std::pair<double, int>> hot;
        for (int f = 0; f < kFloors; ++f) {
            const double rate = sim.predictor().rate(f);
            if (rate > kMinParkingRate) hot.emplace_back(-rate, f);
        }
        std::sort(hot.begin(), hot.end());

        std::array<bool, kMaxElevators> taken{};
        for (const auto& entry : hot) {
            int best = -1;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || taken[e.id] || targetMask(sim, e.id) != 0) continue;
                if (best < 0 || std::abs(e.floor - entry.second) <
                                    std::abs(sim.elevator(best).floor - entry.second)) {
                    best = e.id;
                }
            }
            if (best < 0) break;
            if (best == car) return entry.second;
            taken[best] = true;
        }
        return -1;
    }

private:
    CostWeights effectiveWeights(const Simulation& sim) const {
        CostWeights w = sim.config().weights;
        if (id_ != AlgorithmId::Adaptive) return w;
        const int waiting = sim.waitingCount();
        if (waiting > kBusyQueue) {  // long queues: waiting time first
            w.eta *= 1.5;
            w.usage *= 0.5;
            w.distance *= 0.5;
        } else if (waiting < kQuietQueue) {  // quiet: avoid pointless travel
            w.distance *= 2.0;
            w.usage *= 1.5;
        }
        long long low = -1;
        long long high = 0;
        for (const Elevator& e : sim.elevators()) {
            low = low < 0 ? e.totalUsage : std::min(low, e.totalUsage);
            high = std::max(high, e.totalUsage);
        }
        if (high > 0 && static_cast<double>(high - low) > 0.2 * static_cast<double>(high)) {
            w.usage *= 2.5;  // balance the cars
        }
        Tick oldest = 0;
        for (int f = 0; f < kFloors; ++f) {
            if (!sim.queue(f).empty()) {
                oldest = std::max(oldest,
                                  sim.tick() - sim.passenger(sim.queue(f).front()).waitStartTick);
            }
        }
        if (oldest > w.agingThreshold) {  // somebody waits too long: raise priority
            w.waiting *= 2.0;
            w.agingThreshold = std::max(1, w.agingThreshold * 3 / 4);
        }
        return w;
    }

    // Every term is scaled to roughly [0, 1] so that no unit dominates.
    double costOf(const Simulation& sim, const Elevator& e, int floor, Tick age,
                  FloorMask planned, long long minUsage, long long maxUsage) const {
        const int perFloor = sim.config().building.ticksPerFloor;
        const double etaScale = 2.0 * (kFloors - 1) * perFloor;
        const double eta = estimateArrival(sim, e.id, floor, false) / etaScale;
        const double urgency =
            std::min(1.0, static_cast<double>(age) / weights_.agingThreshold);
        const double load = static_cast<double>(e.load()) / e.capacity;
        const bool conflict = (e.direction == Direction::Up && floor < e.floor) ||
                              (e.direction == Direction::Down && floor > e.floor);
        const FloorMask others = planned & ~floorBit(floor);
        const double stops = static_cast<double>(bitCount(others)) / kFloors;
        const double usage = static_cast<double>(e.totalUsage - minUsage) /
                             static_cast<double>(maxUsage - minUsage + 1);
        int low = e.floor;
        int high = e.floor;
        for (int f = 0; f < kFloors; ++f) {
            if (others & floorBit(f)) {
                low = std::min(low, f);
                high = std::max(high, f);
            }
        }
        const int extra = floor < low ? low - floor : (floor > high ? floor - high : 0);
        const double distance = static_cast<double>(extra) / (kFloors - 1);

        return weights_.eta * eta * (1.0 + weights_.waiting * urgency) + weights_.load * load +
               weights_.direction * (conflict ? 1.0 : 0.0) + weights_.stops * stops +
               weights_.usage * usage + weights_.distance * distance;
    }

    AlgorithmId id_;
    CostWeights weights_;
};

}  // namespace

std::unique_ptr<IDispatchStrategy> makeCostStrategy(AlgorithmId costPredictiveOrAdaptive) {
    return std::make_unique<CostStrategy>(costPredictiveOrAdaptive);
}

}  // namespace elevate
