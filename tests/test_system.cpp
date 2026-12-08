// Reproducibility, interventions, save/load, stress (spec 16.3 / 16.4).
#include <algorithm>
#include <sstream>
#include <vector>

#include "elevate/analytics/metrics.hpp"
#include "elevate/simulation/persistence.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;
using helpers::quiet;

TEST(system, zero_passengers) {
    for (int a = 0; a < kAlgorithmCount; ++a) {
        Simulation sim(quiet(static_cast<AlgorithmId>(a)));
        sim.run(500);
        const Metrics m = computeMetrics(sim);
        CHECK_EQ(m.completedTrips, 0);
        CHECK_EQ(m.travelDistance, 0);
        CHECK(m.meanWait == 0);
        CHECK(m.utilization == 0);
        CHECK(!sim.removePassenger());
    }
}

TEST(system, single_passenger_full_lifecycle) {
    Simulation sim(quiet());
    const int slot = sim.injectPassenger(kLobby, 6);
    CHECK(sim.passenger(slot).state == PassengerState::Waiting);
    std::vector<PassengerState> states{PassengerState::Waiting};
    int requests = 0;
    sim.setEventSink([&](const Event& e) { requests += e.type == EventType::Request ? 1 : 0; });
    for (int t = 0; t < 1000 && sim.activeCount() > 0; ++t) {
        sim.step();
        const PassengerState s = sim.passenger(slot).state;
        if (s != states.back()) states.push_back(s);
    }
    CHECK_EQ(sim.activeCount(), 0);
    CHECK_EQ(sim.stats().exited, 1);
    CHECK(sim.stats().completedTrips >= 2);
    CHECK(states.size() >= 5);
    CHECK(states[1] == PassengerState::Boarding);
    CHECK(states[2] == PassengerState::InElevator);
    CHECK(states[3] == PassengerState::Staying);
    // The second call may be answered in the same tick by a car standing there,
    // so it is observed through the request event.
    CHECK(states[4] == PassengerState::Waiting || states[4] == PassengerState::Boarding);
    CHECK(requests >= 1);
    CHECK(states.back() == PassengerState::Exited);
}

TEST(system, same_seed_same_result_different_seed_differs) {
    for (int a = 0; a < kAlgorithmCount; ++a) {
        const auto algorithm = static_cast<AlgorithmId>(a);
        Simulation first(scenarioConfig(ScenarioId::Normal, algorithm, 42));
        Simulation second(scenarioConfig(ScenarioId::Normal, algorithm, 42));
        Simulation third(scenarioConfig(ScenarioId::Normal, algorithm, 43));
        first.run(1500);
        for (int t = 0; t < 1500; ++t) second.step();  // stepping in any chunks is the same
        third.run(1500);
        CHECK_EQ(first.stateHash(), second.stateHash());
        CHECK(first.stateHash() != third.stateHash());
    }
}

TEST(system, classic_run_regression) {
    // Regression values (recorded from the program): a change here means the
    // Classic Mode behaviour changed. See docs/DEVELOPMENT_LOG.md.
    Simulation sim(classicConfig(2026));
    sim.run(2000);
    const Statistics& s = sim.stats();
    CHECK_EQ(s.offered, 2031);
    CHECK_EQ(s.completedTrips, 1505);
    CHECK_EQ(s.exited, 653);
    CHECK_EQ(s.waits.sum(), 171188);

    // The previous lobby rule must still reproduce the previous values exactly.
    SimulationConfig strict = classicConfig(2026);
    strict.lobbyBoardingRule = LobbyBoardingRule::DesignatedOnly;
    Simulation old(strict);
    old.run(2000);
    CHECK_EQ(old.stats().offered, 2031);
    CHECK_EQ(old.stats().completedTrips, 1137);
    CHECK_EQ(old.stats().exited, 493);
    CHECK_EQ(old.stats().waits.sum(), 191754);
    CHECK_EQ(s.offered, s.spawned + s.rejected);
    CHECK_EQ(s.spawned, s.exited + sim.activeCount());
}

TEST(system, external_demand_is_independent_of_the_algorithm) {
    // Same (tick, destination) arrival offers for every algorithm.
    auto demand = [](AlgorithmId algorithm) {
        SimulationConfig c = classicConfig(77);
        c.algorithm = algorithm;
        c.building.populationCap = 2000;  // nobody is rejected
        Simulation sim(c);
        std::vector<std::pair<Tick, int>> seen;
        for (int t = 0; t < 600; ++t) {
            sim.step();
            std::vector<std::pair<Tick, int>> now;
            for (int slot : sim.activeSlots()) {
                const Passenger& p = sim.passenger(slot);
                if (p.arrivalTick == sim.tick()) now.emplace_back(p.arrivalTick, p.destination);
            }
            std::sort(now.begin(), now.end());
            seen.insert(seen.end(), now.begin(), now.end());
        }
        return seen;
    };
    const auto reference = demand(AlgorithmId::Teacher);
    CHECK(reference.size() > 400);
    for (int a = 1; a < kAlgorithmCount; ++a) {
        CHECK(demand(static_cast<AlgorithmId>(a)) == reference);
    }
}

TEST(system, classic_mode_is_not_affected_by_advanced_settings) {
    Simulation plain(classicConfig(5));
    SimulationConfig tuned = classicConfig(5);
    tuned.weights.eta = 9;
    tuned.weights.usage = 4;
    tuned.weights.agingThreshold = 5;
    Simulation other(tuned);
    plain.run(2000);
    other.run(2000);
    CHECK_EQ(plain.stateHash(), other.stateHash());
}

TEST(system, interventions_keep_data_consistent) {
    Simulation sim(classicConfig(6));
    sim.run(300);
    CHECK(!sim.hasManualIntervention());
    const int before = sim.activeCount();
    CHECK(sim.removePassenger());
    CHECK_EQ(sim.activeCount(), before - 1);
    CHECK_EQ(sim.stats().removed, 1);
    CHECK(sim.hasManualIntervention());
    for (int f = 0; f < kFloors; ++f) {
        if (sim.activeCount() < 150) {
            CHECK(sim.addPassenger(f));
            CHECK_EQ(sim.passenger(sim.queue(f).back()).floor, f);
            CHECK(sim.passenger(sim.queue(f).back()).destination != f);
        }
    }
    CHECK(sim.checkInvariants().empty());
    sim.run(25);
    const int active = sim.activeCount();
    sim.recallElevators();
    CHECK_EQ(sim.activeCount(), active);
    for (const Elevator& e : sim.elevators()) {
        CHECK_EQ(e.floor, kLobby);
        CHECK_EQ(e.moveRemaining, 0);
        CHECK_EQ(e.doorRemaining, 0);
    }
    CHECK(sim.checkInvariants().empty());
    sim.run(500);
    while (sim.removePassenger()) CHECK(sim.checkInvariants().empty());
    CHECK_EQ(sim.activeCount(), 0);
    sim.stopArrivals();
    sim.run(200);
}

TEST(system, add_passenger_respects_the_cap) {
    SimulationConfig c = quiet();
    c.building.populationCap = 3;
    Simulation sim(c);
    CHECK(sim.addPassenger(2));
    CHECK(sim.addPassenger(2));
    CHECK(sim.addPassenger(2));
    CHECK(!sim.addPassenger(2));
    CHECK(!sim.addPassenger(-1));
    CHECK(!sim.addPassenger(12));
    CHECK_EQ(sim.activeCount(), 3);
    CHECK_EQ(sim.stats().offered, sim.stats().spawned + sim.stats().rejected);
}

TEST(system, save_and_load_continue_identically) {
    for (int a = 0; a < kAlgorithmCount; ++a) {
        Simulation original(scenarioConfig(ScenarioId::Failure, static_cast<AlgorithmId>(a), 12));
        original.run(700);
        original.addPassenger(5);
        original.run(1);
        original.removePassenger();
        original.failElevator(1);
        original.run(100);
        original.recoverElevator(1);
        original.recallElevators();
        original.setScenario(ScenarioId::MorningRush);
        original.run(150);
        original.setAlgorithm(AlgorithmId::Look);
        original.run(50);
        original.addPassenger(0);  // action at the very last tick

        std::stringstream file;
        std::string error;
        CHECK(saveSimulation(original, file, error));
        auto loaded = loadSimulation(file, error);
        CHECK(loaded != nullptr);
        CHECK_EQ(loaded->tick(), original.tick());
        CHECK_EQ(loaded->stateHash(), original.stateHash());
        original.run(1000);
        loaded->run(1000);
        CHECK_EQ(loaded->stateHash(), original.stateHash());
        CHECK_EQ(computeMetrics(*loaded).totalWaitingTime,
                 computeMetrics(original).totalWaitingTime);
    }
}

TEST(system, damaged_save_files_are_rejected) {
    Simulation sim(classicConfig(1));
    sim.run(100);
    std::stringstream file;
    std::string error;
    CHECK(saveSimulation(sim, file, error));
    const std::string good = file.str();
    auto rejected = [&](const std::string& text) {
        std::istringstream in(text);
        std::string why;
        return loadSimulation(in, why) == nullptr && !why.empty();
    };
    CHECK(rejected(""));
    CHECK(rejected("hello"));
    CHECK(rejected(good.substr(0, good.size() / 2)));
    std::string tampered = good;
    tampered.replace(tampered.find("set seed 1"), 10, "set seed 2");
    CHECK(rejected(tampered));
    tampered = good;
    tampered.replace(tampered.find("set elevators 3"), 15, "set elevators 0");
    CHECK(rejected(tampered));
    CHECK(rejected(good.substr(0, good.find("tick")) + "tick 99999999999\nhash 1\nend\n"));
    CHECK(rejected(good.substr(0, good.find("tick")) + "action 5 99 0\ntick 100\nhash 1\nend\n"));

    Simulation injected(quiet());
    injected.injectPassenger(1, 0);
    std::stringstream out;
    CHECK(!saveSimulation(injected, out, error));
}

TEST(system, full_house_of_150_people) {
    SimulationConfig c = classicConfig(13);
    c.traffic.initialPopulation = 150;
    c.traffic.initialStayMin = 1;
    c.traffic.initialStayMax = 1;  // everybody calls at once
    for (int a = 0; a < kAlgorithmCount; ++a) {
        c.algorithm = static_cast<AlgorithmId>(a);
        Simulation sim(c);
        CHECK_EQ(sim.activeCount(), 150);
        sim.run(1);
        CHECK_EQ(sim.waitingCount(), 150);
        sim.stopArrivals();
        for (int t = 0; t < 5000 && sim.activeCount() > 0; ++t) sim.step();
        CHECK_EQ(sim.activeCount(), 0);
        CHECK_EQ(sim.stats().exited, 150);
    }
}

TEST(system, long_stress_over_all_scenarios_and_algorithms) {
    // Invariants are validated inside every step.
    for (int s = 0; s < kScenarioCount; ++s) {
        for (int a = 0; a < kAlgorithmCount; ++a) {
            Simulation sim(scenarioConfig(static_cast<ScenarioId>(s), static_cast<AlgorithmId>(a),
                                          100 + s * 10 + a));
            sim.run(3000);
            CHECK(sim.stats().completedTrips > 0);
        }
    }
}

TEST(system, random_failures_and_random_actions) {
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        SimulationConfig c = classicConfig(seed);
        c.algorithm = static_cast<AlgorithmId>(seed % kAlgorithmCount);
        c.traffic.failurePerMille = 5;
        c.traffic.failureDuration = 60;
        Simulation sim(c);
        Draw draw(mixKey(seed, 99));
        for (int t = 0; t < 2000; ++t) {
            sim.step();
            const int action = draw.range(0, 200);
            if (action == 0) sim.addPassenger(draw.range(0, 11));
            if (action == 1) sim.removePassenger();
            if (action == 2) sim.recallElevators();
            if (action == 3) sim.failElevator(draw.range(0, 2));
            if (action == 4) sim.recoverElevator(draw.range(0, 2));
            if (action == 5) sim.setAlgorithm(static_cast<AlgorithmId>(draw.range(0, 7)));
            if (action <= 5) CHECK(sim.checkInvariants().empty());
        }
    }
}

TEST(system, extreme_sandbox_configurations) {
    SimulationConfig c = classicConfig(3);
    c.building.elevators = 8;
    c.building.capacity = 1;
    c.building.ticksPerFloor = 1;
    c.building.minDoorTicks = 1;
    c.traffic.stayMin = 1;
    c.traffic.stayMax = 1;
    c.traffic.returnPercent = 0;  // nobody ever leaves
    for (int a = 0; a < kAlgorithmCount; ++a) {
        c.algorithm = static_cast<AlgorithmId>(a);
        Simulation sim(c);
        sim.run(2000);
        CHECK(sim.activeCount() <= 150);
    }
    c.building.populationCap = 0;
    Simulation empty(c);
    empty.run(100);
    CHECK_EQ(empty.activeCount(), 0);
}

TEST(system, random_configurations_stay_consistent_and_never_deadlock) {
    // Invariants are validated each tick; afterwards everybody must get home.
    for (std::uint64_t trial = 1; trial <= 400; ++trial) {
        Draw draw(mixKey(trial, 4242));
        SimulationConfig c = classicConfig(trial);
        c.algorithm = static_cast<AlgorithmId>(trial % kAlgorithmCount);
        c.building.elevators = draw.range(1, kMaxElevators);
        c.building.capacity = draw.range(1, 12);
        c.building.ticksPerFloor = draw.range(1, 4);
        c.building.populationCap = draw.range(1, 120);
        c.building.minDoorTicks = draw.range(1, 4);
        c.building.doorTenthsPerPerson = draw.range(0, 20);
        c.traffic.arrivalsMax = draw.range(0, 5);
        c.traffic.arrivalPercent = draw.range(0, 100);
        c.traffic.stayMin = draw.range(1, 30);
        c.traffic.stayMax = c.traffic.stayMin + draw.range(0, 50);
        c.traffic.returnPercent = draw.range(60, 100);
        c.traffic.initialPopulation = draw.range(0, c.building.populationCap);
        c.traffic.burstPeriod = draw.percent(30) ? draw.range(20, 200) : 0;
        c.traffic.burstSize = draw.range(0, 30);
        c.traffic.burstFloor = draw.range(1, 11);
        c.traffic.failurePerMille = draw.percent(30) ? draw.range(1, 20) : 0;
        c.traffic.failureDuration = draw.range(1, 80);
        CHECK(validateConfig(c).empty());
        Simulation sim(c);
        sim.run(400);
        sim.stopArrivals();
        // Bursts and failures are scheduled by the traffic: switch to a calm one.
        sim.setScenario(ScenarioId::Low);
        for (int t = 0; t < 40000 && sim.activeCount() > 0; ++t) sim.step();
        CHECK_EQ(sim.activeCount(), 0);
    }
}

TEST(system, lobby_rule_changes_the_state_hash_of_teacher_runs_only) {
    for (int a = 0; a < kAlgorithmCount; ++a) {
        for (ScenarioId scenario : {ScenarioId::Normal, ScenarioId::Lunch, ScenarioId::Failure}) {
            SimulationConfig c = scenarioConfig(scenario, static_cast<AlgorithmId>(a), 19);
            Simulation first(c);
            c.lobbyBoardingRule = LobbyBoardingRule::DesignatedOnly;
            Simulation second(c);
            first.run(2000);
            second.run(2000);
            if (c.algorithm == AlgorithmId::Teacher) {
                CHECK(first.stateHash() != second.stateHash());
            } else {
                CHECK_EQ(first.stateHash(), second.stateHash());
            }
        }
    }
}

TEST(system, lobby_rule_is_saved_loaded_and_verified) {
    for (LobbyBoardingRule rule :
         {LobbyBoardingRule::DesignatedOrUnloading, LobbyBoardingRule::DesignatedOnly}) {
        SimulationConfig c = classicConfig(23);
        c.lobbyBoardingRule = rule;
        Simulation original(c);
        original.run(900);
        std::stringstream file;
        std::string error;
        CHECK(saveSimulation(original, file, error));
        const std::string text = file.str();
        const std::string line = std::string("set lobbyBoardingRule ") + lobbyRuleKey(rule) + "\n";
        CHECK(text.find(line) != std::string::npos);

        std::istringstream in(text);
        auto loaded = loadSimulation(in, error);
        CHECK(loaded != nullptr);
        CHECK(loaded->config().lobbyBoardingRule == rule);
        CHECK_EQ(loaded->stateHash(), original.stateHash());
        original.run(500);
        loaded->run(500);
        CHECK_EQ(loaded->stateHash(), original.stateHash());

        // The other rule produces another state: the stored hash exposes it.
        std::string swapped = text;
        const LobbyBoardingRule other = rule == LobbyBoardingRule::DesignatedOnly
                                            ? LobbyBoardingRule::DesignatedOrUnloading
                                            : LobbyBoardingRule::DesignatedOnly;
        swapped.replace(swapped.find(line), line.size(),
                        std::string("set lobbyBoardingRule ") + lobbyRuleKey(other) + "\n");
        std::istringstream tampered(swapped);
        CHECK(loadSimulation(tampered, error) == nullptr);

        std::string unknown = text;
        unknown.replace(unknown.find(line), line.size(), "set lobbyBoardingRule everybody\n");
        std::istringstream bad(unknown);
        CHECK(loadSimulation(bad, error) == nullptr);

        // A file from before the setting existed has no such line.
        std::string legacy = text;
        legacy.erase(legacy.find(line), line.size());
        std::istringstream old(legacy);
        auto fromLegacy = loadSimulation(old, error);
        CHECK((fromLegacy != nullptr) == (rule == LobbyBoardingRule::DesignatedOnly));
    }
}
