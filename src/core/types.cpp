#include "elevate/core/types.hpp"

namespace elevate {

namespace {
const char* const kLabels[kFloors] = {"1F", "2F", "3F", "4F", "5F", "6F",
                                      "7F", "8F", "9F", "AF", "BF", "CF"};
const char kSymbols[kFloors + 1] = "123456789ABC";
}  // namespace

const char* floorLabel(int floor) { return isFloor(floor) ? kLabels[floor] : "??"; }

char floorSymbol(int floor) { return isFloor(floor) ? kSymbols[floor] : '?'; }

int floorFromSymbol(char symbol) {
    if (symbol >= '1' && symbol <= '9') return symbol - '1';
    if (symbol == 'a' || symbol == 'A') return 9;
    if (symbol == 'b' || symbol == 'B') return 10;
    if (symbol == 'c' || symbol == 'C') return 11;
    return -1;
}

const char* toString(Direction d) {
    switch (d) {
        case Direction::Up: return "UP";
        case Direction::Down: return "DOWN";
        default: return "-";
    }
}

const char* toString(PassengerState s) {
    switch (s) {
        case PassengerState::Waiting: return "WAITING";
        case PassengerState::Boarding: return "BOARDING";
        case PassengerState::InElevator: return "IN_ELEVATOR";
        case PassengerState::Staying: return "STAYING";
        default: return "EXITED";
    }
}

const char* toString(ElevatorState s) {
    switch (s) {
        case ElevatorState::Idle: return "IDLE";
        case ElevatorState::MovingUp: return "MOVING_UP";
        case ElevatorState::MovingDown: return "MOVING_DOWN";
        case ElevatorState::DoorOpen: return "DOOR_OPEN";
        default: return "OUT_OF_SERVICE";
    }
}

char loadSymbol(int load) {
    if (load >= 0 && load <= 9) return static_cast<char>('0' + load);
    return load == 10 ? 'A' : '+';
}

}  // namespace elevate
