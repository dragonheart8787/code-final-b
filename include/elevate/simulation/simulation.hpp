// Discrete time elevator simulation. It knows nothing about terminals, wall
// clock time or files: one call to step() is exactly one time unit.
#pragma once

#include <array>
#include <deque>
#include <functional>
#include <queue>
#include <string>
#include <vector>

#include "elevate/analytics/statistics.hpp"
#include "elevate/core/config.hpp"
#include "elevate/core/rng.hpp"
#include "elevate/dispatcher/controller.hpp"
#include "elevate/entities/elevator.hpp"
#include "elevate/entities/passenger.hpp"
#include "elevate/prediction/demand_predictor.hpp"

namespace elevate {

enum class EventType {
    Arrive,
    Reject,
    Request,
    Board,
    Alight,
    Exit,
    DoorOpen,
    Assign,
    Failure,
    Recover,
    Transfer,
    ManualAdd,
    ManualRemove,
    Recall,
    AlgorithmChange,
    ScenarioChange
};
const char* toString(EventType t);

struct Event {
    Tick tick = 0;
    EventType type = EventType::Arrive;
    int floor = -1;
    int car = -1;
    std::uint64_t passenger = 0;
};

// A user action; replaying them reproduces a saved run.
enum class InterventionType {
    AddPassenger,
    RemovePassenger,
    RecallElevators,
    FailElevator,
    RecoverElevator,
    SetAlgorithm,
    SetScenario,
    StopArrivals
};
constexpr int kInterventionTypeCount = 8;

struct Intervention {
    Tick tick = 0;
    InterventionType type = InterventionType::AddPassenger;
    int argument = 0;
};

class Simulation {
public:
    // Throws std::invalid_argument for an invalid configuration.
    explicit Simulation(const SimulationConfig& config);

    void step();
    void run(Tick ticks);

    // -- read access ---------------------------------------------------------
    Tick tick() const { return tick_; }
    const SimulationConfig& config() const { return config_; }
    const SimulationConfig& initialConfig() const { return initialConfig_; }
    const std::vector<Elevator>& elevators() const { return elevators_; }
    const Elevator& elevator(int car) const { return elevators_[car]; }
    const std::deque<int>& queue(int floor) const { return queues_[floor]; }
    const Passenger& passenger(int slot) const { return pool_[slot]; }
    std::vector<int> activeSlots() const;
    int activeCount() const { return active_; }
    int waitingCount() const;
    int ridingCount() const;
    int stayingCount(int floor) const { return staying_[floor]; }
    int stayingTotal() const;
    int hallAssignee(int floor) const { return controller_.assignee(floor); }
    const CentralController& controller() const { return controller_; }
    const Statistics& stats() const { return stats_; }
    const DemandPredictor& predictor() const { return predictor_; }
    const std::deque<Event>& recentEvents() const { return events_; }
    const std::deque<int>& waitingHistory() const { return waitingHistory_; }
    const std::vector<Intervention>& interventions() const { return interventions_; }
    // True once the user changed the run by hand (results must be labelled).
    bool hasManualIntervention() const;
    // False after test-only helpers were used: such a run cannot be saved.
    bool replayable() const { return replayable_; }
    int doorTicksFor(int transfers) const;
    std::uint64_t stateHash() const;
    // Empty when every invariant holds.
    std::string checkInvariants() const;

    // -- user interventions ----------------------------------------------------
    bool addPassenger(int floor);  // false if the population cap is reached
    bool removePassenger();        // false if nobody can be removed
    void recallElevators();        // every car is moved to 1F instantly
    bool failElevator(int car);
    bool recoverElevator(int car);
    void setAlgorithm(AlgorithmId id);
    void setScenario(ScenarioId id);
    void stopArrivals();  // drain phase of an experiment
    bool apply(const Intervention& action);

    // -- hooks -------------------------------------------------------------
    void setEventSink(std::function<void(const Event&)> sink) { sink_ = std::move(sink); }
    void setValidation(bool enabled) { validate_ = enabled; }

    // -- test helpers (make the run non replayable) --------------------------
    int injectPassenger(int floor, int destination);  // returns slot or -1
    void placeElevator(int car, int floor);
    void setElevatorUsage(int car, long long usage);

private:
    struct StayEntry {
        Tick until;
        std::uint64_t id;
        int slot;
        bool operator>(const StayEntry& o) const {
            return until != o.until ? until > o.until : id > o.id;
        }
    };

    void seedInitialPopulation();
    void applyFailureSchedule();
    void spawnArrivals();
    void expireStays();
    void updateElevators();
    void transferPassengers();
    void dispatch();
    void planMovement();
    void updateStatistics();

    int allocate(std::uint64_t key);
    void release(int slot);
    void startWaiting(int slot, int floor, int destination);
    void startStaying(int slot, int floor, Tick duration);
    void arriveAtDestination(int slot, int car);
    void retire(int slot);
    int chooseDestination(Draw& draw) const;
    bool spawnAtLobby(std::uint64_t key);
    bool spawnWaiting(std::uint64_t key, int floor, int destination);
    int manualDestination(int floor, std::uint64_t key) const;
    void failCar(int car, Tick recoverAt);
    void recoverCar(int car);
    void emit(EventType type, int floor = -1, int car = -1, std::uint64_t passenger = 0);
    void record(InterventionType type, int argument = 0);

    SimulationConfig initialConfig_;
    SimulationConfig config_;
    CentralController controller_;

    Tick tick_ = 0;
    std::vector<Elevator> elevators_;
    std::vector<Passenger> pool_;
    std::vector<int> freeSlots_;
    std::array<std::deque<int>, kFloors> queues_;
    std::array<int, kFloors> staying_{};
    std::priority_queue<StayEntry, std::vector<StayEntry>, std::greater<StayEntry>> stayHeap_;
    int active_ = 0;
    std::uint64_t nextId_ = 1;
    std::uint64_t manualCounter_ = 0;
    bool arrivalsEnabled_ = true;
    bool replayable_ = true;
    bool validate_ = true;

    Statistics stats_;
    DemandPredictor predictor_;
    std::deque<Event> events_;
    std::deque<int> waitingHistory_;
    std::vector<Intervention> interventions_;
    std::function<void(const Event&)> sink_;
};

}  // namespace elevate
