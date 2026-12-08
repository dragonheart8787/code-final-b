// Basic building vocabulary shared by every module.
#pragma once

#include <cstdint>
#include <string>

namespace elevate {

using Tick = long long;
using FloorMask = std::uint32_t;

constexpr int kFloors = 12;             // 1F .. CF
constexpr int kLobby = 0;               // 1F
constexpr int kSecondaryTopFloor = 10;  // BF: highest "second destination" in the assignment
constexpr int kMaxElevators = 8;        // sandbox upper bound

enum class Direction { None, Up, Down };
enum class PassengerState { Waiting, Boarding, InElevator, Staying, Exited };
enum class ElevatorState { Idle, MovingUp, MovingDown, DoorOpen, OutOfService };

// floor index 0..11 <-> "1F".."9F","AF","BF","CF" <-> '1'..'9','A','B','C'
const char* floorLabel(int floor);
char floorSymbol(int floor);
int floorFromSymbol(char symbol);  // -1 if the character names no floor

const char* toString(Direction d);
const char* toString(PassengerState s);
const char* toString(ElevatorState s);

constexpr bool isFloor(int f) { return f >= 0 && f < kFloors; }
constexpr FloorMask floorBit(int f) { return FloorMask{1} << f; }

// Display character for a car load: 0-9, 'A' for ten (assignment rule), '+' above.
char loadSymbol(int load);

}  // namespace elevate
