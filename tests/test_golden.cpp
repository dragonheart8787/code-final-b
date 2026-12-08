// Golden trajectories: Claude Code (an AI) derived the expected values from the rules and wrote
// them down before the program was executed. They were not calculated by hand by a human.
//
// Rules used (docs/ARCHITECTURE.md, docs/ASSUMPTIONS.md):
//   R1  tick order: stay expiry, movement and door timers, leaving/entering,
//       then dispatch and the start of movements.
//   R2  a movement decided in tick t reaches the next floor in tick t+2.
//   R3  doors opened in tick t for n people close in tick t + max(2, ceil(0.7 n));
//       the car may start moving in that same tick.
//   R4  outside 1F any car with room standing where people wait opens at once.
//   R5  a call outside 1F: nearest car, then lowest usage, then lowest number.
//       The 1F call: lowest usage, then lowest number; assigned in the dispatch
//       phase, so the designated car can take people from the next tick.
//   R6  usage grows by (riders + 3) for every floor travelled.
//   R7  waiting time = boarding tick - tick of the request.
//   R8  (lobby rule "designated_or_unloading") a car that is not designated and
//       has somebody leaving at 1F may take people when its doors open (FIFO, up
//       to capacity); otherwise it stays closed; people arriving while its doors
//       are open can only be taken by the designated car.
// Elevators are called E1..E3 (index 0..2); floors 1F..CF are index 0..11.
#include <iostream>
#include <string>
#include <vector>

#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;

namespace {

struct Row {
    std::string what;
    long long expected;
    long long actual;
};

// Prints every hand computed value next to the observed one, then fails if any differ.
void verify(const std::vector<Row>& rows) {
    int mismatches = 0;
    for (const Row& r : rows) {
        const bool same = r.expected == r.actual;
        mismatches += same ? 0 : 1;
        std::cout << "         " << r.what << ": hand " << r.expected << ", program " << r.actual
                  << (same ? "" : "   <-- MISMATCH") << "\n";
    }
    CHECK_EQ(mismatches, 0);
}

// No random arrivals; fixed stay and certain return so nothing depends on chance.
SimulationConfig handConfig(int stay) {
    SimulationConfig c = helpers::quiet();
    c.traffic.stayMin = stay;
    c.traffic.stayMax = stay;
    c.traffic.returnPercent = 100;
    return c;
}

// Tick of the n-th event (0 based) of a type, optionally for one passenger; -1 if none.
Tick eventTick(const std::vector<Event>& events, EventType type, std::uint64_t passenger, int n) {
    for (const Event& e : events) {
        if (e.type == type && (passenger == 0 || e.passenger == passenger) && n-- == 0)
            return e.tick;
    }
    return -1;
}

int eventCar(const std::vector<Event>& events, EventType type, std::uint64_t passenger) {
    for (const Event& e : events) {
        if (e.type == type && e.passenger == passenger) return e.car + 1;  // elevator number
    }
    return -1;
}

}  // namespace

// ---------------------------------------------------------------------------
// Trajectory 1: one person, 1F -> 4F, stays 20, returns, leaves.
// All cars at 1F with usage 0.
//   t0   request at 1F (WAITING)
//   t1   dispatch: 1F -> E1 (usage tie, lowest number)                    R5
//   t2   E1 opens, person BOARDING; waited 2; one person -> 2 ticks       R3 R7
//   t4   doors close (IN_ELEVATOR); E1 starts upward                      R3
//   t6   2F   t8  3F   t10 4F; usage 3 x (1+3) = 12                       R2 R6
//   t10  person leaves the car, STAYING until t30; travel 10-2 = 8
//   t12  doors close, E1 stays at 4F
//   t30  stay ends, request at 4F; E1 stands there -> BOARDING at once,
//        waited 0 (so WAITING is not visible at the end of a tick)        R1 R4
//   t32  IN_ELEVATOR, E1 starts downward
//   t34  3F   t36 2F   t38 1F; person EXITED; travel 38-30 = 8
//   t40  doors close
//   totals: waiting 2, travel 16, trips 2, E1 usage 24, distance 6, E2 = E3 = 0
// ---------------------------------------------------------------------------
TEST(golden, one_passenger_full_lifecycle) {
    Simulation sim(handConfig(20));
    std::vector<Event> events;
    sim.setEventSink([&](const Event& e) { events.push_back(e); });
    const int slot = sim.injectPassenger(kLobby, 3);

    std::vector<std::pair<Tick, PassengerState>> changes;
    PassengerState last = sim.passenger(slot).state;
    Tick reached[kFloors];
    for (Tick& t : reached) t = -1;
    Tick back[kFloors];
    for (Tick& t : back) t = -1;
    Tick lastDoorClose = -1;
    int assigneeAfterTick1 = -1;
    for (int t = 1; t <= 45; ++t) {
        const bool wasOpen = sim.elevator(0).state == ElevatorState::DoorOpen;
        sim.step();
        if (t == 1) assigneeAfterTick1 = sim.hallAssignee(kLobby) + 1;
        const Elevator& e = sim.elevator(0);
        if (t < 30 && reached[e.floor] < 0) reached[e.floor] = sim.tick();
        if (t > 30 && back[e.floor] < 0) back[e.floor] = sim.tick();
        if (wasOpen && e.state != ElevatorState::DoorOpen) lastDoorClose = sim.tick();
        if (sim.passenger(slot).state != last) {
            last = sim.passenger(slot).state;
            changes.emplace_back(sim.tick(), last);
        }
    }

    auto changeTick = [&](std::size_t i, PassengerState s) -> long long {
        return i < changes.size() && changes[i].second == s ? changes[i].first : -1;
    };
    verify({
        {"E number designated at t1", 1, assigneeAfterTick1},
        {"1st BOARDING", 2, changeTick(0, PassengerState::Boarding)},
        {"1st IN_ELEVATOR", 4, changeTick(1, PassengerState::InElevator)},
        {"E1 reaches 2F", 6, reached[1]},
        {"E1 reaches 3F", 8, reached[2]},
        {"E1 reaches 4F", 10, reached[3]},
        {"STAYING", 10, changeTick(2, PassengerState::Staying)},
        {"2nd request", 30, eventTick(events, EventType::Request, 0, 1)},
        {"2nd BOARDING", 30, changeTick(3, PassengerState::Boarding)},
        {"2nd IN_ELEVATOR", 32, changeTick(4, PassengerState::InElevator)},
        {"E1 back at 3F", 34, back[2]},
        {"E1 back at 2F", 36, back[1]},
        {"E1 back at 1F", 38, back[0]},
        {"EXITED", 38, changeTick(5, PassengerState::Exited)},
        {"number of state changes", 6, static_cast<long long>(changes.size())},
        {"last doors close", 40, lastDoorClose},
        {"total waiting", 2, sim.stats().waits.sum()},
        {"total travel", 16, sim.stats().travels.sum()},
        {"completed trips", 2, sim.stats().completedTrips},
        {"E1 usage", 24, sim.elevator(0).totalUsage},
        {"E1 distance", 6, sim.elevator(0).totalDistance},
        {"E2 usage", 0, sim.elevator(1).totalUsage},
        {"E3 usage", 0, sim.elevator(2).totalUsage},
    });
}

// ---------------------------------------------------------------------------
// Trajectory 2: three cars at the same distance (2 floors) from a call on 6F.
// E1 on 4F, E2 and E3 on 8F. A person on 6F wants 1F.
// (a) usage E1=30, E2=10, E3=10
//   t1   E2 assigned (lowest usage, then lowest number); starts down       R5
//   t3   E2 at 7F, usage 10+3 = 13
//   t5   E2 at 6F, usage 16, person boards, waited 5                       R2 R4
//   t7   doors close; down 5 floors with one rider: t9 t11 t13 t15 t17
//   t17  1F, person leaves; travel 17-5 = 12; E2 usage 16 + 5 x 4 = 36
//   E1 and E3 never move.
// (b) all usage 0
//   t1   E1 assigned (lowest number); starts up
//   t3   5F    t5  6F, person boards, waited 5; E1 usage 6
// ---------------------------------------------------------------------------
TEST(golden, three_cars_at_equal_distance) {
    auto place = [](Simulation& sim) {
        sim.placeElevator(0, 3);
        sim.placeElevator(1, 7);
        sim.placeElevator(2, 7);
    };

    Simulation a(handConfig(1000));
    place(a);
    a.setElevatorUsage(0, 30);
    a.setElevatorUsage(1, 10);
    a.setElevatorUsage(2, 10);
    std::vector<Event> events;
    a.setEventSink([&](const Event& e) { events.push_back(e); });
    a.injectPassenger(5, kLobby);
    a.step();
    const int assigned = a.hallAssignee(5) + 1;
    a.run(24);

    Simulation b(handConfig(1000));
    place(b);
    std::vector<Event> second;
    b.setEventSink([&](const Event& e) { second.push_back(e); });
    b.injectPassenger(5, kLobby);
    b.step();
    const int assignedB = b.hallAssignee(5) + 1;
    b.run(4);

    verify({
        {"(a) E number assigned", 2, assigned},
        {"(a) boards", 5, eventTick(events, EventType::Board, 0, 0)},
        {"(a) boards E number", 2, eventCar(events, EventType::Board, 1)},
        {"(a) leaves at 1F", 17, eventTick(events, EventType::Exit, 0, 0)},
        {"(a) waiting", 5, a.stats().waits.sum()},
        {"(a) travel", 12, a.stats().travels.sum()},
        {"(a) E1 usage", 30, a.elevator(0).totalUsage},
        {"(a) E2 usage", 36, a.elevator(1).totalUsage},
        {"(a) E3 usage", 10, a.elevator(2).totalUsage},
        {"(a) E1 floor index", 3, a.elevator(0).floor},
        {"(a) E3 floor index", 7, a.elevator(2).floor},
        {"(b) E number assigned", 1, assignedB},
        {"(b) boards", 5, eventTick(second, EventType::Board, 0, 0)},
        {"(b) boards E number", 1, eventCar(second, EventType::Board, 1)},
        {"(b) E1 usage", 6, b.elevator(0).totalUsage},
        {"(b) E2 usage", 0, b.elevator(1).totalUsage},
        {"(b) E3 usage", 0, b.elevator(2).totalUsage},
    });
}

// ---------------------------------------------------------------------------
// Trajectory 3: a car that is NOT designated unloads at 1F and takes people.
// E1 on 3F (usage 100), E2 on CF (usage 0), E3 on 7F (usage 50).
// t0 requests: P1 on 3F -> 1F; L1 then L2 on 1F -> 5F.
//
// With "designated_or_unloading" (the intended default):
//   t1   E1 stands on 3F -> P1 boards, waited 1; doors until t3          R3 R4
//        1F call -> E2 (usage 0); E2 starts down                          R5
//   t3   E1 starts down (P1 IN_ELEVATOR)
//   t5   E1 at 2F       t7  E1 at 1F: usage 100 + 2 x 4 = 108, P1 leaves
//        E1 is not designated but unloads -> takes L1, L2 (waited 7)      R8
//        3 people through the doors -> ceil(2.1) = 3 ticks, until t10     R3
//        E2 reached 9F (t3, t5, t7; usage 9); the 1F queue is empty, so
//        its assignment ends and it stays on 9F
//   t8   (after the tick) L3 appears on 1F, wants 7F
//   t9   E1 still open: it must not take L3                               R8
//        1F call -> E2 (usage 9 < 50 < 108), starts down
//   t10  E1 closes without L3 (nobody leaves) and starts up               R8
//   t18  E1 at 5F (usage 108 + 4 x 5 = 128): L1, L2 leave, travel 11 each
//   t25  E2 at 1F (8 floors: t11 .. t25; usage 9 + 8 x 3 = 33): L3 boards,
//        waited 25-8 = 17; doors until t27
//   t39  E2 at 7F (6 floors; usage 33 + 6 x 4 = 57): L3 leaves, travel 14
//   totals: waiting 1+7+7+17 = 32, travel 6+11+11+14 = 42, trips 4,
//           usage E1 128, E2 57, E3 50
//
// With "designated_only" (previous behaviour), for reference:
//   t7   E1 unloads P1 only, doors until t9
//   t23  E2 at 1F (11 floors from CF; usage 33): L1, L2, L3 board,
//        waited 23, 23, 15; doors until t26
//   t34  5F, L1 L2 leave (travel 11)      t40  7F, L3 leaves (travel 17)
//   totals: waiting 62, travel 45, usage E1 108, E2 65, E3 50
// ---------------------------------------------------------------------------
TEST(golden, undesignated_car_takes_people_after_unloading_at_lobby) {
    Simulation sim(handConfig(1000));
    sim.placeElevator(0, 2);
    sim.placeElevator(1, 11);
    sim.placeElevator(2, 6);
    sim.setElevatorUsage(0, 100);
    sim.setElevatorUsage(2, 50);
    std::vector<Event> events;
    sim.setEventSink([&](const Event& e) { events.push_back(e); });
    sim.injectPassenger(2, kLobby);  // passenger id 1 = P1
    sim.injectPassenger(kLobby, 4);  // id 2 = L1
    sim.injectPassenger(kLobby, 4);  // id 3 = L2

    sim.step();
    const int designated = sim.hallAssignee(kLobby) + 1;
    sim.run(7);                      // now at tick 8
    const int releasedFloor = sim.elevator(1).floor;
    sim.injectPassenger(kLobby, 6);  // id 4 = L3, requested at tick 8
    sim.step();                      // tick 9
    const int redesignated = sim.hallAssignee(kLobby) + 1;
    const long long lobbyAtTick9 = static_cast<long long>(sim.queue(kLobby).size());
    sim.run(36);                     // tick 45

    verify({
        {"E number designated at t1", 2, designated},
        {"P1 boards", 1, eventTick(events, EventType::Board, 1, 0)},
        {"P1 leaves", 7, eventTick(events, EventType::Exit, 1, 0)},
        {"L1 boards", 7, eventTick(events, EventType::Board, 2, 0)},
        {"L1 boards E number", 1, eventCar(events, EventType::Board, 2)},
        {"L2 boards", 7, eventTick(events, EventType::Board, 3, 0)},
        {"E2 floor index at t8", 8, releasedFloor},
        {"E number designated at t9", 2, redesignated},
        {"people still on 1F at t9", 1, lobbyAtTick9},
        {"L3 boards", 25, eventTick(events, EventType::Board, 4, 0)},
        {"L3 boards E number", 2, eventCar(events, EventType::Board, 4)},
        {"L1 reaches 5F", 18, eventTick(events, EventType::Alight, 2, 0)},
        {"L3 reaches 7F", 39, eventTick(events, EventType::Alight, 4, 0)},
        {"total waiting", 32, sim.stats().waits.sum()},
        {"total travel", 42, sim.stats().travels.sum()},
        {"completed trips", 4, sim.stats().completedTrips},
        {"E1 usage", 128, sim.elevator(0).totalUsage},
        {"E2 usage", 57, sim.elevator(1).totalUsage},
        {"E3 usage", 50, sim.elevator(2).totalUsage},
    });
}

// The "designated_only" numbers listed in the comment of trajectory 3 above, which
// were written down before the first execution.
TEST(golden, same_setting_with_designated_only) {
    SimulationConfig c = handConfig(1000);
    c.lobbyBoardingRule = LobbyBoardingRule::DesignatedOnly;
    Simulation sim(c);
    sim.placeElevator(0, 2);
    sim.placeElevator(1, 11);
    sim.placeElevator(2, 6);
    sim.setElevatorUsage(0, 100);
    sim.setElevatorUsage(2, 50);
    std::vector<Event> events;
    sim.setEventSink([&](const Event& e) { events.push_back(e); });
    sim.injectPassenger(2, kLobby);
    sim.injectPassenger(kLobby, 4);
    sim.injectPassenger(kLobby, 4);
    sim.run(8);
    sim.injectPassenger(kLobby, 6);
    sim.run(37);
    verify({
        {"L1 boards", 23, eventTick(events, EventType::Board, 2, 0)},
        {"L2 boards", 23, eventTick(events, EventType::Board, 3, 0)},
        {"L3 boards", 23, eventTick(events, EventType::Board, 4, 0)},
        {"L1 reaches 5F", 34, eventTick(events, EventType::Alight, 2, 0)},
        {"L3 reaches 7F", 40, eventTick(events, EventType::Alight, 4, 0)},
        {"total waiting", 62, sim.stats().waits.sum()},
        {"total travel", 45, sim.stats().travels.sum()},
        {"E1 usage", 108, sim.elevator(0).totalUsage},
        {"E2 usage", 65, sim.elevator(1).totalUsage},
        {"E3 usage", 50, sim.elevator(2).totalUsage},
    });
}
