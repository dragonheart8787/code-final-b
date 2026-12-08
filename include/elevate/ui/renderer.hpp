// Draws the screens. Reads the simulation, never changes it.
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "elevate/simulation/simulation.hpp"
#include "elevate/ui/canvas.hpp"

namespace elevate::ui {

enum class Page { Building, Statistics, Inspect, Help };

struct ViewState {
    Page page = Page::Building;
    std::string mode = "CLASSIC";
    bool paused = false;
    int ticksPerSecond = 5;
    std::string message;
    int inspectIndex = 0;  // which active passenger is shown on the Inspect page
};

constexpr int kMinWidth = 80;
constexpr int kMinHeight = 24;

void renderSimulation(Canvas& canvas, const Simulation& sim, const ViewState& view);
void renderMenu(Canvas& canvas, const std::string& title, const std::vector<std::string>& items,
                int selected, const std::vector<std::string>& notes);
void renderText(Canvas& canvas, const std::string& title, const std::vector<std::string>& lines,
                int firstLine, const std::string& footer);

// Column chart of the newest `width` values; the top row is the maximum.
std::vector<std::string> columnChart(const std::deque<int>& values, int width, int height);
std::vector<std::string> helpLines();

}  // namespace elevate::ui
