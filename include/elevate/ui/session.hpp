// One interactive simulation: keyboard commands -> simulation actions. No curses.
#pragma once

#include <memory>
#include <string>

#include "elevate/simulation/simulation.hpp"
#include "elevate/ui/renderer.hpp"

namespace elevate::ui {

// Keys that are not printable characters.
constexpr int kKeyUp = 1000;
constexpr int kKeyDown = 1001;
constexpr int kKeyTab = '\t';

enum class SessionMode { Classic, Advanced, Sandbox };

class Session {
public:
    Session(std::unique_ptr<Simulation> sim, SessionMode mode, std::string savePath,
            int speedIndex = 2);

    // Returns false when the user wants to leave the simulation screen.
    bool handleKey(int key);
    // Direct forms of the M, F and E keys for front ends with selection lists.
    // They follow the same Classic Mode restriction; false when refused.
    bool chooseAlgorithm(AlgorithmId algorithm);
    bool chooseScenario(ScenarioId scenario);
    bool toggleElevator(int car);
    // Run the ticks due after `seconds` of wall clock time (display speed only).
    void advance(double seconds);

    const Simulation& simulation() const { return *sim_; }
    const ViewState& view() const { return view_; }
    SessionMode mode() const { return mode_; }

    static constexpr int kSpeedCount = 8;
    static int speed(int index);

private:
    bool advancedOnly();
    void setSpeed(int index);
    void applyModeLabel();

    std::unique_ptr<Simulation> sim_;
    SessionMode mode_;
    std::string savePath_;
    ViewState view_;
    int speedIndex_;
    double pendingTicks_ = 0;
    bool choosingElevator_ = false;
};

}  // namespace elevate::ui
