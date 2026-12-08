// Simulation engine. Order of events inside one tick (see docs/ARCHITECTURE.md):
//   0. scheduled failures / recoveries
//   1. new passengers appear
//   2. stay timers expire
//   3. expired stays become new ride requests
//   4. waiting queues are updated (part of 1 and 3)
//   5. elevators advance (movement and door timers)
//   6. passengers leave and enter elevators
//   7. central dispatch: assign calls, then start movements
//   8. statistics
//   9. invariant validation
//  10. rendering is done by the caller, outside the engine
#include "elevate/simulation/simulation.hpp"

#include <algorithm>
#include <stdexcept>

namespace elevate {

namespace {
constexpr std::size_t kEventHistory = 500;
constexpr std::size_t kWaitingHistory = 512;
}  // namespace

const char* toString(EventType t) {
    switch (t) {
        case EventType::Arrive: return "ARRIVE";
        case EventType::Reject: return "REJECT";
        case EventType::Request: return "REQUEST";
        case EventType::Board: return "BOARD";
        case EventType::Alight: return "ALIGHT";
        case EventType::Exit: return "EXIT";
        case EventType::DoorOpen: return "DOOR_OPEN";
        case EventType::Assign: return "ASSIGN";
        case EventType::Failure: return "FAILURE";
        case EventType::Recover: return "RECOVER";
        case EventType::Transfer: return "TRANSFER";
        case EventType::ManualAdd: return "MANUAL_ADD";
        case EventType::ManualRemove: return "MANUAL_REMOVE";
        case EventType::Recall: return "RECALL";
        case EventType::AlgorithmChange: return "ALGORITHM";
        case EventType::ScenarioChange: return "SCENARIO";
    }
    return "?";
}

Simulation::Simulation(const SimulationConfig& config)
    : initialConfig_(config), config_(config), controller_(config.algorithm) {
    const std::string problem = validateConfig(config);
    if (!problem.empty()) throw std::invalid_argument(problem);
    elevators_.resize(static_cast<std::size_t>(config_.building.elevators));
    for (int i = 0; i < config_.building.elevators; ++i) {
        elevators_[i].id = i;
        elevators_[i].capacity = config_.building.capacity;
    }
    seedInitialPopulation();
}

void Simulation::run(Tick ticks) {
    for (Tick i = 0; i < ticks; ++i) step();
}

void Simulation::step() {
    ++tick_;
    applyFailureSchedule();
    spawnArrivals();        // 1, 4
    expireStays();          // 2, 3, 4
    updateElevators();      // 5
    transferPassengers();   // 6
    dispatch();             // 7
    planMovement();         // 7
    updateStatistics();     // 8
    if (validate_) {        // 9
        const std::string problem = checkInvariants();
        if (!problem.empty()) {
            throw std::logic_error("invariant violated at tick " + std::to_string(tick_) + ": " +
                                   problem);
        }
    }
}

int Simulation::doorTicksFor(int transfers) const {
    const BuildingConfig& b = config_.building;
    const int needed = (transfers * b.doorTenthsPerPerson + 9) / 10;  // ceil without floats
    return std::max(b.minDoorTicks, needed);
}

// -- passenger bookkeeping ---------------------------------------------------

int Simulation::allocate(std::uint64_t key) {
    int slot;
    if (!freeSlots_.empty()) {
        slot = freeSlots_.back();
        freeSlots_.pop_back();
    } else {
        slot = static_cast<int>(pool_.size());
        pool_.emplace_back();
    }
    pool_[slot] = Passenger{};
    pool_[slot].id = nextId_++;
    pool_[slot].itineraryKey = key;
    pool_[slot].arrivalTick = tick_;
    ++active_;
    ++stats_.spawned;
    return slot;
}

void Simulation::release(int slot) {
    pool_[slot].state = PassengerState::Exited;
    pool_[slot].elevator = -1;
    freeSlots_.push_back(slot);
    --active_;
}

void Simulation::retire(int slot) {
    const Passenger& p = pool_[slot];
    if (p.waitEvents > 0) {
        ++stats_.retiredPassengersWithWait;
        stats_.retiredPassengerWaitSum += p.totalWaitingTime;
    }
    release(slot);
}

void Simulation::startWaiting(int slot, int floor, int destination) {
    Passenger& p = pool_[slot];
    p.state = PassengerState::Waiting;
    p.floor = floor;
    p.destination = destination;
    p.waitStartTick = tick_;
    p.elevator = -1;
    queues_[floor].push_back(slot);
    predictor_.recordRequest(floor, destination);
    emit(EventType::Request, floor, -1, p.id);
}

void Simulation::startStaying(int slot, int floor, Tick duration) {
    Passenger& p = pool_[slot];
    p.state = PassengerState::Staying;
    p.floor = floor;
    p.destination = floor;
    p.elevator = -1;
    p.stayUntilTick = tick_ + duration;
    ++staying_[floor];
    stayHeap_.push({p.stayUntilTick, p.id, slot});
}

int Simulation::chooseDestination(Draw& draw) const {
    const auto& weight = config_.traffic.destinationWeight;
    int total = 0;
    for (int f = 1; f < kFloors; ++f) total += weight[f];
    int pick = draw.range(1, total);
    for (int f = 1; f < kFloors; ++f) {
        pick -= weight[f];
        if (pick <= 0) return f;
    }
    return kFloors - 1;
}

bool Simulation::spawnWaiting(std::uint64_t key, int floor, int destination) {
    ++stats_.offered;
    if (active_ >= config_.building.populationCap) {
        ++stats_.rejected;
        emit(EventType::Reject, floor);
        return false;
    }
    const int slot = allocate(key);
    emit(EventType::Arrive, floor, -1, pool_[slot].id);
    startWaiting(slot, floor, destination);
    return true;
}

bool Simulation::spawnAtLobby(std::uint64_t key) {
    Draw draw(mixKey(key, stream::kDecision));
    return spawnWaiting(key, kLobby, chooseDestination(draw));
}

void Simulation::seedInitialPopulation() {
    const TrafficConfig& t = config_.traffic;
    for (int i = 0; i < t.initialPopulation; ++i) {
        const std::uint64_t key = mixKey(config_.seed, stream::kInitial, 0, i);
        Draw draw(mixKey(key, stream::kDecision));
        const int floor = chooseDestination(draw);
        const int stay = draw.range(t.initialStayMin, t.initialStayMax);
        ++stats_.offered;
        const int slot = allocate(key);
        startStaying(slot, floor, stay);
    }
}

// -- tick phases ---------------------------------------------------------------

void Simulation::applyFailureSchedule() {
    for (Elevator& e : elevators_) {
        if (!e.inService() && e.recoverAtTick > 0 && tick_ >= e.recoverAtTick) recoverCar(e.id);
    }
    const TrafficConfig& t = config_.traffic;
    if (t.failurePeriod > 0 && t.failureDuration > 0 && tick_ % t.failurePeriod == 0) {
        const int car = static_cast<int>((tick_ / t.failurePeriod - 1) % config_.building.elevators);
        if (elevators_[car].inService()) failCar(car, tick_ + t.failureDuration);
    }
    if (t.failurePerMille > 0) {
        for (const Elevator& e : elevators_) {
            Draw draw(mixKey(config_.seed, stream::kFailure, tick_, e.id));
            if (e.inService() && draw.range(1, 1000) <= t.failurePerMille) {
                failCar(e.id, tick_ + std::max(1, t.failureDuration));
            }
        }
    }
}

void Simulation::spawnArrivals() {
    if (!arrivalsEnabled_) return;
    const TrafficConfig& t = config_.traffic;
    Draw draw(mixKey(config_.seed, stream::kArrivals, tick_));
    if (draw.percent(t.arrivalPercent)) {
        const int count = draw.range(t.arrivalsMin, t.arrivalsMax);
        for (int i = 0; i < count; ++i) {
            spawnAtLobby(mixKey(config_.seed, stream::kPassenger, tick_, i));
        }
    }
    if (t.burstPeriod > 0 && tick_ % t.burstPeriod == 0) {
        for (int i = 0; i < t.burstSize; ++i) {
            const std::uint64_t key = mixKey(config_.seed, stream::kBurst, tick_, i);
            spawnWaiting(key, t.burstFloor, kLobby);
        }
    }
}

void Simulation::expireStays() {
    const TrafficConfig& t = config_.traffic;
    while (!stayHeap_.empty() && stayHeap_.top().until <= tick_) {
        const StayEntry entry = stayHeap_.top();
        stayHeap_.pop();
        Passenger& p = pool_[entry.slot];
        // Entries of removed passengers are discarded lazily.
        if (p.id != entry.id || p.state != PassengerState::Staying) continue;
        --staying_[p.floor];

        Draw draw(mixKey(p.itineraryKey, stream::kDecision, p.completedTrips + 1));
        int destination = kLobby;
        if (!draw.percent(t.returnPercent)) {
            // "Second destination" is another floor from 2F to BF (never CF).
            const int from = p.floor;
            const bool excludesOne = from >= 1 && from <= kSecondaryTopFloor;
            destination = draw.range(1, excludesOne ? kSecondaryTopFloor - 1 : kSecondaryTopFloor);
            if (excludesOne && destination >= from) ++destination;
        }
        startWaiting(entry.slot, p.floor, destination);
    }
}

void Simulation::updateElevators() {
    for (Elevator& e : elevators_) {
        if (!e.inService()) continue;
        if (e.moveRemaining > 0) {
            if (--e.moveRemaining == 0) {
                e.floor += e.direction == Direction::Up ? 1 : -1;
                ++e.totalDistance;
                if (e.load() == 0) ++e.emptyDistance;
                if (e.repositioning) ++e.repositionDistance;
                e.totalUsage += e.load() + 3;  // assignment formula, per floor travelled
            }
        } else if (e.state == ElevatorState::DoorOpen) {
            ++e.doorElapsed;
            if (--e.doorRemaining <= 0) {
                e.doorRemaining = 0;
                e.state = ElevatorState::Idle;
                for (int slot : e.onboard) {
                    if (pool_[slot].state == PassengerState::Boarding) {
                        pool_[slot].state = PassengerState::InElevator;
                    }
                }
            }
        }
    }
}

void Simulation::arriveAtDestination(int slot, int car) {
    Passenger& p = pool_[slot];
    const Tick travel = tick_ - p.boardingTick;
    p.floor = p.destination;
    p.destinationArrivalTick = tick_;
    p.totalTravelTime += travel;
    ++p.completedTrips;
    stats_.travels.add(travel);
    ++stats_.completedTrips;
    ++elevators_[car].completedTrips;
    emit(EventType::Alight, p.floor, car, p.id);

    if (p.floor == kLobby) {
        ++stats_.exited;
        emit(EventType::Exit, kLobby, car, p.id);
        retire(slot);
        return;
    }
    Draw draw(mixKey(p.itineraryKey, stream::kDecision, 1000 + p.completedTrips));
    startStaying(slot, p.floor, draw.range(config_.traffic.stayMin, config_.traffic.stayMax));
}

void Simulation::transferPassengers() {
    for (Elevator& e : elevators_) {
        if (!e.inService() || e.betweenFloors()) continue;
        const int floor = e.floor;
        const bool open = e.state == ElevatorState::DoorOpen;

        int alighted = 0;
        if (!open) {
            auto keep = e.onboard.begin();
            std::vector<int> leaving;
            for (int slot : e.onboard) {
                if (pool_[slot].destination == floor) {
                    leaving.push_back(slot);
                } else {
                    *keep++ = slot;
                }
            }
            e.onboard.erase(keep, e.onboard.end());
            for (int slot : leaving) arriveAtDestination(slot, e.id);
            alighted = static_cast<int>(leaving.size());
        }

        int boarded = 0;
        std::deque<int>& queue = queues_[floor];
        const IDispatchStrategy& strategy = controller_.strategy();
        const bool stopsHere = open || alighted > 0 || hallAssignee(floor) == e.id ||
                               strategy.stopsOpportunistically(*this, e.id, floor);
        if (!queue.empty() && stopsHere && strategy.allowsBoarding(*this, e.id, floor, alighted > 0)) {
            while (!queue.empty() && e.hasSpace()) {
                const int slot = queue.front();
                queue.pop_front();
                Passenger& p = pool_[slot];
                const Tick waited = tick_ - p.waitStartTick;
                p.state = PassengerState::Boarding;
                p.boardingTick = tick_;
                p.totalWaitingTime += waited;
                ++p.waitEvents;
                p.elevator = e.id;
                stats_.waits.add(waited);
                if (waited > config_.starvationThreshold) ++stats_.starvedEvents;
                e.onboard.push_back(slot);
                ++boarded;
                emit(EventType::Board, floor, e.id, p.id);
            }
        }

        if (alighted + boarded == 0) continue;
        if (!open) {
            e.state = ElevatorState::DoorOpen;
            e.doorTransfers = alighted + boarded;
            e.doorElapsed = 0;
            e.doorRemaining = doorTicksFor(e.doorTransfers);
            ++e.doorOperations;
            emit(EventType::DoorOpen, floor, e.id);
        } else {
            // People joined an open car: the stop lasts as long as the new total requires.
            e.doorTransfers += boarded;
            e.doorRemaining =
                std::max(e.doorRemaining, doorTicksFor(e.doorTransfers) - e.doorElapsed);
        }
    }
}

void Simulation::dispatch() {
    const Assignments before = controller_.assignments();
    controller_.dispatch(*this);
    for (int f = 0; f < kFloors; ++f) {
        const int car = controller_.assignee(f);
        if (car >= 0 && car != before[f]) emit(EventType::Assign, f, car);
    }
}

void Simulation::planMovement() {
    for (Elevator& e : elevators_) {
        if (!e.inService() || e.betweenFloors() || e.state == ElevatorState::DoorOpen) continue;
        const RouteDecision route = controller_.route(*this, e.id);
        e.repositioning = route.repositioning;
        if (route.direction == Direction::None) {
            e.state = ElevatorState::Idle;
            if (!route.hasWork) e.direction = Direction::None;
            continue;
        }
        e.direction = route.direction;
        e.state = route.direction == Direction::Up ? ElevatorState::MovingUp
                                                   : ElevatorState::MovingDown;
        e.moveRemaining = config_.building.ticksPerFloor;
    }
}

void Simulation::updateStatistics() {
    for (Elevator& e : elevators_) {
        switch (e.state) {
            case ElevatorState::Idle: ++e.idleTicks; break;
            case ElevatorState::MovingUp:
            case ElevatorState::MovingDown: ++e.movingTicks; break;
            case ElevatorState::DoorOpen: ++e.doorOpenTicks; break;
            case ElevatorState::OutOfService: ++e.outOfServiceTicks; break;
        }
        e.loadTickSum += e.load();
    }
    const int waiting = waitingCount();
    stats_.queueLengthSum += waiting;
    stats_.maxQueueLength = std::max(stats_.maxQueueLength, waiting);
    waitingHistory_.push_back(waiting);
    if (waitingHistory_.size() > kWaitingHistory) waitingHistory_.pop_front();
    predictor_.endTick();
}

// -- queries ---------------------------------------------------------------

int Simulation::waitingCount() const {
    int n = 0;
    for (const auto& q : queues_) n += static_cast<int>(q.size());
    return n;
}

int Simulation::ridingCount() const {
    int n = 0;
    for (const Elevator& e : elevators_) n += e.load();
    return n;
}

int Simulation::stayingTotal() const {
    int n = 0;
    for (int v : staying_) n += v;
    return n;
}

std::vector<int> Simulation::activeSlots() const {
    std::vector<int> slots;
    for (int i = 0; i < static_cast<int>(pool_.size()); ++i) {
        if (pool_[i].state != PassengerState::Exited) slots.push_back(i);
    }
    return slots;
}

void Simulation::emit(EventType type, int floor, int car, std::uint64_t passenger) {
    const Event event{tick_, type, floor, car, passenger};
    events_.push_back(event);
    if (events_.size() > kEventHistory) events_.pop_front();
    if (sink_) sink_(event);
}

}  // namespace elevate
