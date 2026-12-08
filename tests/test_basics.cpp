// Assignment section 3: building, passengers, elevators (spec 16.1).
#include <algorithm>
#include <cstring>
#include <map>
#include <set>

#include "elevate/analytics/metrics.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;
using helpers::quiet;

TEST(basics, floor_labels_and_index_conversion) {
    const char* labels[] = {"1F", "2F", "3F", "4F", "5F", "6F",
                            "7F", "8F", "9F", "AF", "BF", "CF"};
    CHECK_EQ(kFloors, 12);
    for (int f = 0; f < kFloors; ++f) {
        CHECK(std::strcmp(floorLabel(f), labels[f]) == 0);
        CHECK_EQ(floorSymbol(f), labels[f][0]);
        CHECK_EQ(floorFromSymbol(floorSymbol(f)), f);
    }
    CHECK_EQ(floorFromSymbol('a'), 9);
    CHECK_EQ(floorFromSymbol('0'), -1);
    CHECK_EQ(floorFromSymbol('d'), -1);
}

TEST(basics, load_symbol_ten_is_A) {
    for (int n = 0; n <= 9; ++n) CHECK_EQ(loadSymbol(n), static_cast<char>('0' + n));
    CHECK_EQ(loadSymbol(10), 'A');
}

TEST(basics, classic_configuration_matches_assignment) {
    const SimulationConfig c = classicConfig(7);
    CHECK_EQ(c.building.elevators, 3);
    CHECK_EQ(c.building.capacity, 10);
    CHECK_EQ(c.building.ticksPerFloor, 2);
    CHECK_EQ(c.building.populationCap, 150);
    CHECK_EQ(c.traffic.arrivalsMin, 0);
    CHECK_EQ(c.traffic.arrivalsMax, 2);
    CHECK_EQ(c.traffic.stayMin, 20);
    CHECK_EQ(c.traffic.stayMax, 100);
    CHECK_EQ(c.traffic.returnPercent, 80);
    CHECK(c.lobbyBoardingRule == LobbyBoardingRule::DesignatedOrUnloading);
    CHECK(teacherDeviations(c).empty());
    Simulation sim(c);
    CHECK_EQ(sim.elevators().size(), static_cast<std::size_t>(3));
    for (const Elevator& e : sim.elevators()) {
        CHECK_EQ(e.floor, kLobby);
        CHECK_EQ(e.load(), 0);
        CHECK(e.state == ElevatorState::Idle);
        CHECK(e.direction == Direction::None);
        CHECK_EQ(e.totalUsage, 0);
    }
}

TEST(basics, arrivals_are_zero_to_two_per_tick_at_lobby) {
    Simulation sim(classicConfig(3));
    std::map<Tick, int> perTick;
    sim.setEventSink([&](const Event& e) {
        if (e.type == EventType::Arrive || e.type == EventType::Reject) {
            CHECK_EQ(e.floor, kLobby);
            ++perTick[e.tick];
        }
    });
    sim.run(2000);
    std::set<int> counts;
    for (const auto& entry : perTick) {
        CHECK(entry.second >= 1 && entry.second <= 2);
        counts.insert(entry.second);
    }
    CHECK_EQ(counts.size(), static_cast<std::size_t>(2));
    CHECK(perTick.size() < 2000);  // some ticks have no arrival
    const double mean = static_cast<double>(sim.stats().offered) / 2000.0;
    CHECK(mean > 0.9 && mean < 1.1);
}

TEST(basics, elevator_takes_two_ticks_per_floor) {
    Simulation sim(quiet());
    sim.injectPassenger(5, 0);  // somebody waits on 6F
    sim.step();                 // tick 1: call assigned, car starts
    const int car = sim.hallAssignee(5);
    CHECK(car >= 0);
    CHECK_EQ(sim.elevator(car).floor, 0);
    for (int floor = 1; floor <= 5; ++floor) {
        sim.step();
        CHECK_EQ(sim.elevator(car).floor, floor - 1);
        sim.step();
        CHECK_EQ(sim.elevator(car).floor, floor);
    }
    CHECK_EQ(sim.tick(), 11);
    CHECK(sim.elevator(car).state == ElevatorState::DoorOpen);
    CHECK_EQ(sim.elevator(car).load(), 1);
    CHECK_EQ(sim.stats().waits.sum(), 11);
}

TEST(basics, door_time_is_ceil_of_people_times_07_at_least_two) {
    Simulation sim(quiet());
    const int expected[] = {2, 2, 2, 3, 3, 4, 5, 5, 6, 7, 7};  // 0..10 people
    for (int n = 0; n <= 10; ++n) CHECK_EQ(sim.doorTicksFor(n), expected[n]);
    CHECK_EQ(sim.doorTicksFor(20), 14);
}

TEST(basics, door_stays_open_for_the_computed_time) {
    Simulation sim(quiet());
    for (int i = 0; i < 10; ++i) sim.injectPassenger(kLobby, 5);
    sim.step();  // assign
    sim.step();  // board all ten
    const int car = sim.hallAssignee(kLobby) >= 0 ? sim.hallAssignee(kLobby) : 0;
    CHECK(sim.elevator(car).state == ElevatorState::DoorOpen);
    CHECK_EQ(sim.elevator(car).load(), 10);
    int open = 0;
    while (sim.elevator(car).state == ElevatorState::DoorOpen) {
        sim.step();
        ++open;
        CHECK(open < 20);
    }
    CHECK_EQ(open, 7);  // ceil(10 * 0.7)
}

TEST(basics, passengers_change_from_boarding_to_in_elevator) {
    Simulation sim(quiet());
    const int slot = sim.injectPassenger(kLobby, 3);
    sim.run(2);
    CHECK(sim.passenger(slot).state == PassengerState::Boarding);
    sim.run(2);
    CHECK(sim.passenger(slot).state == PassengerState::InElevator);
}

TEST(basics, capacity_never_exceeds_ten_and_extra_people_wait) {
    Simulation sim(quiet());
    for (int i = 0; i < 25; ++i) sim.injectPassenger(4, 0);  // leave on arrival
    int maxLoad = 0;
    for (int t = 0; t < 400; ++t) {
        sim.step();
        for (const Elevator& e : sim.elevators()) maxLoad = std::max(maxLoad, e.load());
    }
    CHECK_EQ(maxLoad, 10);
    CHECK_EQ(sim.stats().completedTrips, 25);
}

TEST(basics, full_car_passes_waiting_people_but_still_unloads) {
    SimulationConfig c = quiet();
    c.building.elevators = 1;
    Simulation sim(c);
    for (int i = 0; i < 10; ++i) sim.injectPassenger(kLobby, 6);
    sim.run(2);
    CHECK_EQ(sim.elevator(0).load(), 10);
    const int late = sim.injectPassenger(3, 9);  // waits on 4F, on the way
    while (sim.elevator(0).floor != 3) sim.step();
    CHECK(sim.elevator(0).state != ElevatorState::DoorOpen);
    CHECK(sim.passenger(late).state == PassengerState::Waiting);
    while (sim.elevator(0).floor != 6) sim.step();
    CHECK(sim.elevator(0).state == ElevatorState::DoorOpen);
    CHECK_EQ(sim.elevator(0).load(), 0);
    CHECK_EQ(sim.stats().completedTrips, 10);
}

TEST(basics, passengers_board_regardless_of_travel_direction) {
    SimulationConfig c = quiet();
    c.building.elevators = 1;
    Simulation sim(c);
    sim.injectPassenger(kLobby, 9);  // car goes up
    sim.run(2);
    const int down = sim.injectPassenger(4, 1);  // wants to go down from 5F
    while (sim.elevator(0).floor != 4) sim.step();
    CHECK(sim.passenger(down).state == PassengerState::Boarding);  // unconditional entry
}

TEST(basics, usage_adds_load_plus_three_per_floor) {
    SimulationConfig c = quiet();
    c.building.elevators = 1;
    c.traffic.stayMin = c.traffic.stayMax = 100000;  // arrivals upstairs stay put
    Simulation sim(c);
    sim.injectPassenger(kLobby, 4);
    sim.injectPassenger(kLobby, 4);
    sim.run(60);
    CHECK_EQ(sim.elevator(0).totalDistance, 4);
    CHECK_EQ(sim.elevator(0).totalUsage, 4 * (2 + 3));
    sim.injectPassenger(2, 0);  // empty car travels 4F -> 3F first
    sim.run(60);
    CHECK_EQ(sim.elevator(0).totalUsage, 20 + 2 * 3 + 2 * (1 + 3));
    CHECK_EQ(sim.elevator(0).emptyDistance, 2);
}

TEST(basics, returning_to_lobby_leaves_the_system) {
    Simulation sim(quiet());
    sim.injectPassenger(7, 0);
    sim.run(100);
    CHECK_EQ(sim.activeCount(), 0);
    CHECK_EQ(sim.stats().exited, 1);
}

TEST(basics, stay_time_is_between_20_and_100) {
    Simulation sim(classicConfig(11));
    int shortest = 1000;
    int longest = 0;
    for (int t = 0; t < 4000; ++t) {
        sim.step();
        for (int slot : sim.activeSlots()) {
            const Passenger& p = sim.passenger(slot);
            if (p.state == PassengerState::Staying && p.destinationArrivalTick == sim.tick()) {
                const int stay = static_cast<int>(p.stayUntilTick - sim.tick());
                shortest = std::min(shortest, stay);
                longest = std::max(longest, stay);
                CHECK_EQ(p.remainingStayTime(sim.tick()), stay);
            }
        }
    }
    CHECK(shortest >= 20);
    CHECK(longest <= 100);
    CHECK(shortest <= 25);
    CHECK(longest >= 95);
}

TEST(basics, eighty_percent_return_and_second_floor_is_2F_to_BF) {
    // Many independent stays, observed through the request events.
    long long toLobby = 0;
    long long elsewhere = 0;
    std::set<int> others;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Simulation sim(classicConfig(seed));
        for (int t = 0; t < 5000; ++t) {
            sim.step();
            for (int f = 1; f < kFloors; ++f) {
                for (int slot : sim.queue(f)) {
                    const Passenger& p = sim.passenger(slot);
                    if (p.waitStartTick != sim.tick()) continue;
                    CHECK(p.destination != f);
                    if (p.destination == kLobby) {
                        ++toLobby;
                    } else {
                        ++elsewhere;
                        CHECK(p.destination >= 1 && p.destination <= kSecondaryTopFloor);
                        others.insert(p.destination);
                    }
                }
            }
        }
    }
    const long long total = toLobby + elsewhere;
    CHECK(total > 3000);
    const double share = static_cast<double>(toLobby) / total;
    CHECK(share > 0.775 && share < 0.825);
    CHECK_EQ(others.size(), static_cast<std::size_t>(10));  // every floor 2F..BF, never CF
}

TEST(basics, initial_destinations_cover_2F_to_CF) {
    Simulation sim(classicConfig(5));
    std::set<int> destinations;
    for (int t = 0; t < 500; ++t) {
        sim.step();
        for (int slot : sim.queue(kLobby)) destinations.insert(sim.passenger(slot).destination);
    }
    CHECK_EQ(destinations.count(kLobby), static_cast<std::size_t>(0));
    CHECK_EQ(destinations.size(), static_cast<std::size_t>(11));
}

TEST(basics, population_cap_of_150_stops_arrivals) {
    SimulationConfig c = classicConfig(2);
    c.traffic.arrivalsMin = 5;
    c.traffic.arrivalsMax = 5;
    Simulation sim(c);
    int maxActive = 0;
    for (int t = 0; t < 600; ++t) {
        sim.step();
        maxActive = std::max(maxActive, sim.activeCount());
    }
    CHECK_EQ(maxActive, 150);
    CHECK(sim.stats().rejected > 0);
    CHECK_EQ(sim.stats().offered, sim.stats().spawned + sim.stats().rejected);
    CHECK_EQ(sim.stats().offered, 3000);
}

TEST(basics, waiting_time_totals_and_means) {
    SimulationConfig c = quiet();
    c.building.elevators = 1;
    Simulation sim(c);
    sim.injectPassenger(2, 0);  // 3F: boards after assignment + 2 floors
    sim.run(5);
    const Metrics m = computeMetrics(sim);
    CHECK_EQ(m.waitEvents, 1);
    CHECK_EQ(m.totalWaitingTime, 5);
    CHECK(m.meanWait == 5.0);
    CHECK(m.meanWaitPerPassenger == 5.0);
    CHECK(m.maxWait == 5.0);
    sim.injectPassenger(11, 0);  // a second person, still waiting
    sim.run(3);
    const Metrics pending = computeMetrics(sim);
    CHECK_EQ(pending.waitEvents, 1);
    CHECK_EQ(pending.totalWaitingTime, 5 + 3);
    CHECK(pending.meanWaitWithPending == 4.0);
    CHECK(pending.meanWaitPerPassenger == 4.0);
}

TEST(basics, percentiles_use_nearest_rank) {
    Histogram h;
    for (int v = 1; v <= 100; ++v) h.add(v);
    CHECK_EQ(h.percentile(50), 50);
    CHECK_EQ(h.percentile(95), 95);
    CHECK_EQ(h.percentile(99), 99);
    CHECK_EQ(h.percentile(100), 100);
    CHECK_EQ(h.max(), 100);
    CHECK(h.mean() == 50.5);
    CHECK_EQ(Histogram{}.percentile(95), 0);
}

TEST(basics, invalid_configurations_are_rejected) {
    auto invalid = [](const char* key, const char* value) {
        SimulationConfig c = classicConfig(1);
        CHECK(setConfigValue(c, key, value));
        return !validateConfig(c).empty();
    };
    CHECK(invalid("elevators", "0"));
    CHECK(invalid("elevators", "9"));
    CHECK(invalid("capacity", "-1"));
    CHECK(invalid("stayMin", "0"));
    CHECK(invalid("returnPercent", "101"));
    CHECK(invalid("arrivalsMin", "3"));
    SimulationConfig c = classicConfig(1);
    CHECK(!setConfigValue(c, "capacity", "ten"));
    CHECK(!setConfigValue(c, "capacity", "10x"));
    CHECK(!setConfigValue(c, "capacity", ""));
    CHECK(!setConfigValue(c, "seed", "-5"));
    CHECK(!setConfigValue(c, "nothing", "1"));
    CHECK(!setConfigValue(c, "lobbyBoardingRule", "everybody"));
    CHECK(!setConfigValue(c, "lobbyBoardingRule", "1"));
    CHECK(setConfigValue(c, "lobbyBoardingRule", "designated_only"));
    CHECK(c.lobbyBoardingRule == LobbyBoardingRule::DesignatedOnly);
    CHECK_EQ(getConfigValue(c, "lobbyBoardingRule"), std::string("designated_only"));
    CHECK(validateConfig(c).empty());
    CHECK_EQ(teacherDeviations(c).size(), static_cast<std::size_t>(1));
    c.lobbyBoardingRule = static_cast<LobbyBoardingRule>(7);
    CHECK(!validateConfig(c).empty());
    c.lobbyBoardingRule = LobbyBoardingRule::DesignatedOrUnloading;
    c.building.elevators = 0;
    bool threw = false;
    try {
        Simulation sim(c);
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(basics, sandbox_deviations_are_listed) {
    SimulationConfig c = classicConfig(1);
    c.building.capacity = 12;
    c.algorithm = AlgorithmId::Look;
    c.traffic.destinationWeight[3] = 9;
    c.weights.eta = 3.0;  // weights are not a deviation from building rules
    CHECK_EQ(teacherDeviations(c).size(), static_cast<std::size_t>(3));
    SimulationConfig custom = classicConfig(1);
    custom.scenario = ScenarioId::Custom;  // same values as the assignment
    CHECK(teacherDeviations(custom).empty());
}
