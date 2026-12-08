// Entry point of the curses user interface.
#pragma once

#include <cstdint>
#include <string>

namespace elevate::ui {

struct AppOptions {
    std::uint64_t seed = 1;
    bool color = true;
    bool startClassic = false;    // skip the main menu
    std::string loadPath;         // open a save file directly
    std::string savePath = "elevate.sav";
    std::string smokeReport;      // non empty: scripted self test, report written here
};

int runApp(const AppOptions& options);

}  // namespace elevate::ui
