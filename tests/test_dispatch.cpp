// Central control rules and every algorithm (spec 16.2).
#include <algorithm>
#include <set>

#include "elevate/analytics/metrics.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;
using helpers::quiet;

namespace {

const AlgorithmId kAll[] = {AlgorithmId::Teacher, AlgorithmId::Fcfs,       AlgorithmId::Nearest,
                            AlgorithmId::Scan,    AlgorithmId::Look,       AlgorithmId::Cost,
                            AlgorithmId::Predictive, AlgorithmId::Adaptive};

// Stop external arrivals and require every request to be served in bounded time.
bool drains(Simulation& sim, Tick limit) {
    sim.stopArrivals();
    for (Tick t = 0; t < limit; ++t) {
        if (sim.activeCount() == 0) return true;
        sim.step();
    }
    return sim.activeCount() == 0;
}

}  // namespace

TEST(dispatch, nearest_car_serves_calls_outside_lobby) {
    Simulation sim(quiet());
    sim.placeElevator(0, 0);
    sim.placeElevator(1, 6);
    sim.placeElevator(2, 11);
    sim.injectPassenger(8, 0);
    sim.step();
    CHECK_EQ(sim.hallAssignee(8), 1);
}

TEST(dispatch, equal_distance_compares_usage_then_id) {
    Simulation sim(quiet());
    sim.injectPassenger(5, 0);
    sim.step();
    CHECK_EQ(sim.hallAssignee(5), 0);  // same floor, same usage: lowest id

    Simulation other(quiet());
    other.setElevatorUsage(0, 50);
    other.setElevatorUsage(1, 10);
    other.setElevatorUsage(2, 30);
    other.injectPassenger(5, 0);
    other.step();
    CHECK_EQ(other.hallAssignee(5), 1);
}

TEST(dispatch, lobby_uses_lowest_usage_even_when_it_is_far_away) {
    Simulation sim(quiet());
    sim.placeElevator(2, 9);
    sim.setElevatorUsage(0, 100);
    sim.setElevatorUsage(1, 200);
    sim.setElevatorUsage(2, 5);
    const int slot = sim.injectPassenger(kLobby, 4);
    sim.step();
    CHECK_EQ(sim.hallAssignee(kLobby), 2);
    // Cars 0 and 1 stand at 1F but must not open for the waiting person.
    sim.run(5);
    CHECK(sim.passenger(slot).state == PassengerState::Waiting);
    CHECK(sim.elevator(0).state != ElevatorState::DoorOpen);
    CHECK(sim.elevator(1).state != ElevatorState::DoorOpen);
    sim.run(20);
    CHECK_EQ(sim.passenger(slot).elevator, 2);
}

// Classic Mode, seed 1, tick 19: E2 has just left 1F (usage not counted yet, still
// 0) and E3 stands idle at 1F (usage 0). The 1F call must go to E3.
TEST(dispatch, lobby_usage_tie_prefers_car_standing_at_lobby) {
    Simulation sim(classicConfig(1));
    sim.run(19);
    const Elevator& leaving = sim.elevator(1);
    const Elevator& standing = sim.elevator(2);
    // The situation itself.
    CHECK_EQ(leaving.floor, kLobby);
    CHECK(leaving.betweenFloors());
    CHECK_EQ(leaving.totalUsage, 0);
    CHECK_EQ(standing.floor, kLobby);
    CHECK(!standing.betweenFloors());
    CHECK_EQ(standing.totalUsage, 0);
    CHECK(sim.elevator(0).totalUsage > 0);
    CHECK(!sim.queue(kLobby).empty());
    // The rule.
    CHECK_EQ(sim.hallAssignee(kLobby), 2);
}

TEST(dispatch, full_nearest_car_is_not_eligible) {
    SimulationConfig c = quiet();
    c.building.elevators = 2;
    c.building.capacity = 2;
    Simulation sim(c);
    sim.placeElevator(1, 11);
    sim.injectPassenger(3, 8);
    sim.injectPassenger(3, 8);
    for (int t = 0; t < 100 && sim.elevator(0).load() < 2; ++t) sim.step();
    CHECK_EQ(sim.elevator(0).load(), 2);
    sim.injectPassenger(3, 9);
    sim.step();
    CHECK_EQ(sim.hallAssignee(3), 1);
}

TEST(dispatch, one_car_per_floor_even_with_many_waiting) {
    for (AlgorithmId algorithm : kAll) {
        Simulation sim(quiet(algorithm));
        for (int i = 0; i < 5; ++i) sim.injectPassenger(6, 0);
        sim.step();
        int movingUp = 0;
        for (const Elevator& e : sim.elevators()) {
            movingUp += e.state == ElevatorState::MovingUp && !e.repositioning ? 1 : 0;
        }
        CHECK_EQ(movingUp, 1);
    }
}

TEST(dispatch, simultaneous_calls_use_several_cars) {
    for (AlgorithmId algorithm : kAll) {
        Simulation sim(quiet(algorithm));
        sim.injectPassenger(3, 0);
        sim.injectPassenger(7, 0);
        sim.injectPassenger(11, 0);
        sim.run(80);
        CHECK_EQ(sim.stats().completedTrips, 3);
    }
}

TEST(dispatch, crowded_lobby_is_cleared_by_every_algorithm) {
    for (AlgorithmId algorithm : kAll) {
        Simulation sim(quiet(algorithm));
        for (int i = 0; i < 100; ++i) sim.injectPassenger(kLobby, 1 + i % 11);
        CHECK(drains(sim, 3000));
        CHECK_EQ(sim.stats().exited, 100);
    }
}

TEST(dispatch, requests_during_movement_are_served) {
    for (AlgorithmId algorithm : kAll) {
        Simulation sim(quiet(algorithm));
        sim.injectPassenger(11, 0);
        sim.run(7);
        sim.injectPassenger(2, 9);
        sim.injectPassenger(9, 1);
        CHECK(drains(sim, 1000));
    }
}

TEST(dispatch, look_finishes_current_direction_before_reversing) {
    CHECK(lookDirection(5, Direction::Up, floorBit(8) | floorBit(1)) == Direction::Up);
    CHECK(lookDirection(8, Direction::Up, floorBit(1)) == Direction::Down);
    CHECK(lookDirection(5, Direction::Down, floorBit(8) | floorBit(1)) == Direction::Down);
    CHECK(lookDirection(5, Direction::None, floorBit(6) | floorBit(0)) == Direction::Up);
    CHECK(lookDirection(5, Direction::Up, floorBit(5)) == Direction::None);
    CHECK(lookDirection(5, Direction::Up, 0) == Direction::None);
}

TEST(dispatch, scan_sweeps_to_the_end_of_the_building) {
    CHECK(scanDirection(8, Direction::Up, floorBit(1)) == Direction::Up);
    CHECK(scanDirection(11, Direction::Up, floorBit(1)) == Direction::Down);
    CHECK(scanDirection(3, Direction::Down, floorBit(9)) == Direction::Down);
    CHECK(scanDirection(0, Direction::Down, floorBit(9)) == Direction::Up);
    CHECK(scanDirection(4, Direction::Up, 0) == Direction::None);
}

TEST(dispatch, fcfs_serves_the_oldest_call_first) {
    SimulationConfig c = quiet(AlgorithmId::Fcfs);
    c.building.elevators = 1;
    Simulation sim(c);
    const int first = sim.injectPassenger(10, 0);
    sim.step();
    const int second = sim.injectPassenger(2, 11);  // on the way, but younger
    while (sim.passenger(first).state == PassengerState::Waiting) sim.step();
    CHECK(sim.passenger(second).state == PassengerState::Waiting);
}

TEST(dispatch, long_waiting_calls_are_not_starved) {
    for (AlgorithmId algorithm : kAll) {
        SimulationConfig c = classicConfig(9);
        c.algorithm = algorithm;
        Simulation sim(c);
        Tick worst = 0;
        for (int t = 0; t < 6000; ++t) {
            sim.step();
            for (int f = 0; f < kFloors; ++f) {
                if (!sim.queue(f).empty() && f != kLobby) {
                    worst = std::max(worst,
                                     sim.tick() - sim.passenger(sim.queue(f).front()).waitStartTick);
                }
            }
        }
        CHECK(worst < 600);  // no floor above the lobby is ignored
        CHECK(drains(sim, 6000));
    }
}

TEST(dispatch, predictive_parks_idle_cars_and_counts_the_distance) {
    SimulationConfig c = quiet(AlgorithmId::Predictive);
    Simulation sim(c);
    for (int round = 0; round < 6; ++round) {
        sim.injectPassenger(7, 0);
        sim.run(40);
    }
    const Metrics m = computeMetrics(sim);
    CHECK(m.repositionDistance > 0);
    CHECK(m.repositionDistance <= m.emptyDistance);

    SimulationConfig plain = quiet(AlgorithmId::Cost);
    Simulation base(plain);
    for (int round = 0; round < 6; ++round) {
        base.injectPassenger(7, 0);
        base.run(40);
    }
    CHECK_EQ(computeMetrics(base).repositionDistance, 0);
}

TEST(dispatch, failure_keeps_passengers_and_reassigns_calls) {
    for (AlgorithmId algorithm : kAll) {
        Simulation sim(quiet(algorithm));
        for (int i = 0; i < 8; ++i) sim.injectPassenger(kLobby, 9);
        for (int t = 0; t < 10 && sim.ridingCount() == 0; ++t) sim.step();
        sim.run(8);
        int car = -1;
        for (const Elevator& e : sim.elevators()) {
            if (e.load() > 0) car = e.id;
        }
        CHECK(car >= 0);
        const int before = sim.activeCount();
        CHECK(sim.failElevator(car));
        CHECK(!sim.failElevator(car));
        CHECK_EQ(sim.activeCount(), before);
        CHECK_EQ(sim.elevator(car).load(), 0);
        CHECK(sim.elevator(car).state == ElevatorState::OutOfService);
        CHECK(sim.stats().transfers > 0);
        CHECK(sim.checkInvariants().empty());
        const int floor = sim.elevator(car).floor;
        sim.run(5);
        for (int f = 0; f < kFloors; ++f) CHECK(sim.hallAssignee(f) != car);
        CHECK_EQ(sim.elevator(car).floor, floor);
        CHECK(drains(sim, 2000));
        CHECK_EQ(sim.stats().removed, 0);
    }
}

TEST(dispatch, recovered_car_serves_again) {
    SimulationConfig c = quiet();
    c.building.elevators = 1;
    Simulation sim(c);
    CHECK(sim.failElevator(0));
    sim.injectPassenger(3, 0);
    sim.run(30);
    CHECK_EQ(sim.stats().completedTrips, 0);
    CHECK(sim.recoverElevator(0));
    CHECK(!sim.recoverElevator(0));
    sim.run(30);
    CHECK_EQ(sim.stats().completedTrips, 1);
}

TEST(dispatch, scheduled_failures_fail_and_recover) {
    Simulation sim(scenarioConfig(ScenarioId::Failure, AlgorithmId::Look, 4));
    int recoveries = 0;
    sim.setEventSink([&](const Event& e) { recoveries += e.type == EventType::Recover ? 1 : 0; });
    sim.run(3500);
    CHECK_EQ(sim.stats().failures, 3);
    CHECK_EQ(recoveries, 3);
}

TEST(dispatch, switching_algorithm_keeps_every_passenger) {
    Simulation sim(classicConfig(8));
    sim.run(500);
    for (AlgorithmId algorithm : kAll) {
        const int before = sim.activeCount();
        sim.setAlgorithm(algorithm);
        CHECK_EQ(sim.activeCount(), before);
        CHECK(sim.checkInvariants().empty());
        sim.run(200);
    }
    CHECK(drains(sim, 6000));
    CHECK_EQ(sim.stats().spawned, sim.stats().exited);
}

TEST(dispatch, no_car_stands_still_with_work_and_no_call_is_forgotten) {
    // A dispatcher defect of this kind would silently distort every benchmark.
    for (AlgorithmId algorithm : kAll) {
        for (ScenarioId scenario : {ScenarioId::Normal, ScenarioId::Low, ScenarioId::Lunch,
                                    ScenarioId::Failure}) {
            Simulation sim(scenarioConfig(scenario, algorithm, 31));
            for (int t = 0; t < 3000; ++t) {
                sim.step();
                int usable = 0;
                for (const Elevator& e : sim.elevators()) {
                    if (!e.inService()) continue;
                    usable += e.hasSpace() ? 1 : 0;
                    const FloorMask work = targetMask(sim, e.id);
                    if (e.state == ElevatorState::Idle && work != 0) {
                        CHECK((work & floorBit(e.floor)) != 0);  // opens next tick
                    }
                }
                int waitingFloors = 0;
                int assigned = 0;
                int heldByOpenDoors = 0;  // call already emptied, doors still open there
                for (int f = 0; f < kFloors; ++f) {
                    const int car = sim.hallAssignee(f);
                    if (sim.queue(f).empty()) {
                        heldByOpenDoors += car >= 0 ? 1 : 0;
                        continue;
                    }
                    ++waitingFloors;
                    assigned += car >= 0 ? 1 : 0;
                }
                // FCFS gives each car at most one call; the others assign every call.
                const int expected = usable == 0 ? 0
                                     : algorithm == AlgorithmId::Fcfs
                                         ? std::min(waitingFloors, usable - heldByOpenDoors)
                                         : waitingFloors;
                CHECK(assigned >= expected);
            }
        }
    }
}

TEST(dispatch, unloading_car_takes_lobby_queue_in_order_up_to_capacity) {
    for (LobbyBoardingRule rule :
         {LobbyBoardingRule::DesignatedOrUnloading, LobbyBoardingRule::DesignatedOnly}) {
        SimulationConfig c = quiet();
        c.building.capacity = 3;
        c.lobbyBoardingRule = rule;
        Simulation sim(c);
        sim.placeElevator(0, 2);
        sim.placeElevator(1, 11);
        sim.setElevatorUsage(0, 100);
        sim.setElevatorUsage(2, 50);
        sim.placeElevator(2, 6);
        sim.injectPassenger(2, kLobby);  // gets off at 1F from E1
        std::vector<int> queued;
        for (int i = 0; i < 5; ++i) queued.push_back(sim.injectPassenger(kLobby, 4));
        sim.run(7);  // E1 reaches 1F; E2 (designated) is still on its way
        const bool takes = rule == LobbyBoardingRule::DesignatedOrUnloading;
        CHECK_EQ(sim.elevator(0).load(), takes ? 3 : 0);
        for (int i = 0; i < 5; ++i) {
            CHECK((sim.passenger(queued[i]).state == PassengerState::Boarding) == (takes && i < 3));
        }
        CHECK_EQ(sim.hallAssignee(kLobby), 1);  // the designation itself is unchanged
    }
}
