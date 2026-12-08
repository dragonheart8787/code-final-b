// Teacher Baseline (assignment section 3.4):
//   * a call outside 1F gets the nearest eligible car;
//   * at 1F the eligible car with the lowest usage is designated to open.
// Whether another car that unloads at 1F may also take people is the setting
// lobbyBoardingRule.
// Ties and eligibility are assumptions, see docs/ASSUMPTIONS.md.
#include <cstdlib>
#include <tuple>

#include "elevate/simulation/simulation.hpp"
#include "strategies.hpp"

namespace elevate {

namespace {

class TeacherStrategy final : public IDispatchStrategy {
public:
    AlgorithmId id() const override { return AlgorithmId::Teacher; }

    void assign(const Simulation& sim, Assignments& hall) override {
        for (int floor = 0; floor < kFloors; ++floor) {
            // An assignment is kept until served: re-evaluating usage every tick
            // would make cars swap the 1F duty while travelling towards it.
            if (hall[floor] >= 0 || sim.queue(floor).empty()) continue;
            int best = -1;
            std::tuple<long long, long long, int> bestKey;
            for (const Elevator& e : sim.elevators()) {
                if (!e.inService() || !e.hasSpace()) continue;
                const long long distance = std::abs(e.floor - floor);
                // 1F tie on usage: a car standing at 1F beats one elsewhere or between floors.
                const long long away = e.floor == kLobby && !e.betweenFloors() ? 0 : 1;
                const auto key = floor == kLobby
                                     ? std::make_tuple(e.totalUsage, away, e.id)
                                     : std::make_tuple(distance, e.totalUsage, e.id);
                if (best < 0 || key < bestKey) {
                    best = e.id;
                    bestKey = key;
                }
            }
            hall[floor] = best;
        }
    }

    bool allowsBoarding(const Simulation& sim, int car, int floor, bool unloading) const override {
        if (floor != kLobby || sim.hallAssignee(kLobby) == car) return true;
        return unloading &&
               sim.config().lobbyBoardingRule == LobbyBoardingRule::DesignatedOrUnloading;
    }
};

}  // namespace

std::unique_ptr<IDispatchStrategy> makeTeacherStrategy() {
    return std::make_unique<TeacherStrategy>();
}

}  // namespace elevate
