#include "elevate/ui/session.hpp"

#include <algorithm>
#include <cctype>

#include "elevate/analytics/export.hpp"
#include "elevate/simulation/persistence.hpp"

namespace elevate::ui {

namespace {
constexpr int kSpeeds[Session::kSpeedCount] = {1, 2, 5, 10, 20, 50, 100, 500};
}

int Session::speed(int index) {
    return kSpeeds[std::max(0, std::min(index, kSpeedCount - 1))];
}

Session::Session(std::unique_ptr<Simulation> sim, SessionMode mode, std::string savePath,
                 int speedIndex)
    : sim_(std::move(sim)), mode_(mode), savePath_(std::move(savePath)), speedIndex_(speedIndex) {
    setSpeed(speedIndex);
    applyModeLabel();
}

void Session::applyModeLabel() {
    view_.mode = mode_ == SessionMode::Classic    ? "CLASSIC"
                 : mode_ == SessionMode::Advanced ? "ADVANCED"
                                                  : "SANDBOX";
}

void Session::setSpeed(int index) {
    speedIndex_ = std::max(0, std::min(index, kSpeedCount - 1));
    view_.ticksPerSecond = kSpeeds[speedIndex_];
}

void Session::advance(double seconds) {
    if (view_.paused || view_.page == Page::Help) {
        pendingTicks_ = 0;
        return;
    }
    pendingTicks_ += std::min(seconds, 0.5) * view_.ticksPerSecond;
    for (; pendingTicks_ >= 1.0; pendingTicks_ -= 1.0) sim_->step();
}

bool Session::advancedOnly() {
    if (mode_ != SessionMode::Classic) return true;
    view_.message = "Classic Mode keeps the assignment rules: not available here";
    return false;
}

bool Session::chooseAlgorithm(AlgorithmId algorithm) {
    view_.message.clear();
    if (!advancedOnly()) return false;
    if (algorithm == sim_->config().algorithm) return true;
    sim_->setAlgorithm(algorithm);
    view_.message = std::string("algorithm: ") + algorithmName(algorithm);
    return true;
}

bool Session::chooseScenario(ScenarioId scenario) {
    view_.message.clear();
    if (!advancedOnly()) return false;
    if (scenario == sim_->config().scenario) return true;
    sim_->setScenario(scenario);
    view_.message = std::string("scenario: ") + scenarioName(scenario);
    return true;
}

bool Session::toggleElevator(int car) {
    view_.message.clear();
    choosingElevator_ = false;
    if (!advancedOnly()) return false;
    const std::string name = "E" + std::to_string(car + 1);
    if (sim_->failElevator(car)) {
        view_.message = name + " is out of service";
    } else if (sim_->recoverElevator(car)) {
        view_.message = name + " back in service";
    } else {
        view_.message = "no such elevator - cancelled";
        return false;
    }
    return true;
}

bool Session::handleKey(int key) {
    if (view_.page == Page::Help) {
        view_.page = Page::Building;
        return true;
    }
    view_.message.clear();
    const int letter = key >= 0 && key < 128 ? std::toupper(key) : key;

    if (choosingElevator_) {
        choosingElevator_ = false;
        const int car = key - '1';
        if (car < 0 || car >= static_cast<int>(sim_->elevators().size())) {
            view_.message = "no such elevator - cancelled";
        } else if (sim_->failElevator(car)) {
            view_.message = "E" + std::string(1, static_cast<char>(key)) + " is out of service";
        } else if (sim_->recoverElevator(car)) {
            view_.message = "E" + std::string(1, static_cast<char>(key)) + " back in service";
        }
        return true;
    }

    const int floor = key >= 0 && key < 128 ? floorFromSymbol(static_cast<char>(key)) : -1;
    if (floor >= 0) {
        view_.message = sim_->addPassenger(floor)
                            ? std::string("added a person on ") + floorLabel(floor)
                            : std::string("population limit reached");
        return true;
    }

    switch (letter) {
        case 'Q': return false;
        case ' ':
            view_.paused = !view_.paused;
            break;
        case 'N':
            view_.paused = true;
            sim_->step();
            break;
        case '+':
        case '=':
        case ']': setSpeed(speedIndex_ + 1); break;
        case '[': setSpeed(speedIndex_ - 1); break;
        case '-':
            view_.message = sim_->removePassenger() ? "removed one person" : "nobody to remove";
            break;
        case 'R':
            sim_->recallElevators();
            view_.message = "all elevators recalled to 1F (manual intervention)";
            break;
        case 'M':
            if (advancedOnly()) {
                const int next =
                    (static_cast<int>(sim_->config().algorithm) + 1) % kAlgorithmCount;
                sim_->setAlgorithm(static_cast<AlgorithmId>(next));
                view_.message = std::string("algorithm: ") +
                                algorithmName(static_cast<AlgorithmId>(next));
            }
            break;
        case 'F':
            if (advancedOnly()) {
                // "Custom" is only reachable when the run started with it.
                const int count = kScenarioCount - 1;
                const int next = (static_cast<int>(sim_->config().scenario) + 1) % count;
                sim_->setScenario(static_cast<ScenarioId>(next));
                view_.message =
                    std::string("scenario: ") + scenarioName(static_cast<ScenarioId>(next));
            }
            break;
        case 'E':
            if (advancedOnly()) {
                choosingElevator_ = true;
                view_.message = "fail / recover which elevator? press its number";
            }
            break;
        case 'I':
            view_.page = view_.page == Page::Inspect ? Page::Building : Page::Inspect;
            break;
        case kKeyTab:
            view_.page = view_.page == Page::Building     ? Page::Statistics
                         : view_.page == Page::Statistics ? Page::Inspect
                                                          : Page::Building;
            break;
        case kKeyUp: --view_.inspectIndex; break;
        case kKeyDown: ++view_.inspectIndex; break;
        case 'H':
        case '?': view_.page = Page::Help; break;
        case 'S': {
            std::string error;
            view_.message = saveSimulationFile(*sim_, savePath_, error)
                                ? "saved to " + savePath_
                                : "save failed: " + error;
            break;
        }
        case 'L': {
            std::string error;
            auto loaded = loadSimulationFile(savePath_, error);
            if (!loaded) {
                view_.message = "load failed: " + error;
            } else if (mode_ == SessionMode::Classic &&
                       !teacherDeviations(loaded->config()).empty()) {
                view_.message = "that save is not a Classic run: load it from the main menu";
            } else {
                sim_ = std::move(loaded);
                view_.paused = true;
                view_.message = "loaded " + savePath_ + " (paused)";
            }
            break;
        }
        case 'X': {
            const std::string error = exportSnapshot(*sim_, "elevate_export");
            view_.message = error.empty() ? "exported elevate_export_*.csv / .json" : error;
            break;
        }
        default: break;
    }
    return true;
}

}  // namespace elevate::ui
