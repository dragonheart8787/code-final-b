// Curses front end (PDCurses on Windows, ncurses elsewhere).
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "elevate/analytics/benchmark.hpp"
#include "elevate/simulation/persistence.hpp"
#include "elevate/ui/app.hpp"
#include "elevate/ui/session.hpp"

// Included last: curses defines macros that would clobber C++ member names.
#define NCURSES_NOMACROS
#include <curses.h>

namespace elevate::ui {

namespace {

constexpr int kKeyLeft = 1002;
constexpr int kKeyRight = 1003;
constexpr int kKeyEnter = '\n';
constexpr int kNoKey = -1;

class Terminal {
public:
    explicit Terminal(bool color) {
        initscr();
        cbreak();
        noecho();
        keypad(stdscr, TRUE);
        curs_set(0);
        useColor(color);
    }
    ~Terminal() { endwin(); }
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    void useColor(bool wanted) {
        color_ = wanted && has_colors() != FALSE;
        if (color_ && !started_) {
            start_color();
            const short foreground[kStyleCount] = {
                COLOR_WHITE, COLOR_BLACK, COLOR_CYAN,   COLOR_BLUE,   COLOR_GREEN, COLOR_CYAN,
                COLOR_YELLOW, COLOR_RED,  COLOR_YELLOW, COLOR_MAGENTA, COLOR_BLACK};
            for (short i = 0; i < kStyleCount; ++i) {
                const Style s = static_cast<Style>(i);
                const short background = s == Style::Title      ? COLOR_CYAN
                                         : s == Style::Selected ? COLOR_YELLOW
                                                                : COLOR_BLACK;
                init_pair(static_cast<short>(i + 1), foreground[i], background);
            }
            started_ = true;
        }
        bkgd(color_ ? COLOR_PAIR(1) : A_NORMAL);
    }

    int width() const { return getmaxx(stdscr); }
    int height() const { return getmaxy(stdscr); }

    // Waits up to `milliseconds`; returns kNoKey when nothing was pressed.
    int read(int milliseconds) {
        timeout(milliseconds);
        const int ch = getch();
        if (ch == ERR) return kNoKey;
#ifdef KEY_RESIZE
        if (ch == KEY_RESIZE) {
#ifdef PDCURSES
            resize_term(0, 0);
#endif
            clear();
            return kNoKey;
        }
#endif
        if (ch == KEY_UP) return kKeyUp;
        if (ch == KEY_DOWN) return kKeyDown;
        if (ch == KEY_LEFT) return kKeyLeft;
        if (ch == KEY_RIGHT) return kKeyRight;
        if (ch == '\r' || ch == '\n' || ch == KEY_ENTER) return kKeyEnter;
#ifdef PADENTER
        if (ch == PADENTER) return kKeyEnter;
        if (ch == PADPLUS) return '+';
        if (ch == PADMINUS) return '-';
#endif
        return ch < 256 ? ch : kNoKey;
    }

    // erase() + refresh() lets curses send only the cells that changed (no flicker).
    void show(const Canvas& canvas) {
        erase();
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 0; x < canvas.width(); ++x) {
                const Cell& cell = canvas.at(x, y);
                if (cell.ch == ' ' && cell.style == Style::Normal) continue;
                attrset(attributes(cell.style));
                mvaddch(y, x, static_cast<unsigned char>(cell.ch));
            }
        }
        attrset(A_NORMAL);
        refresh();
    }

    Canvas canvas() const { return Canvas(width(), height()); }

private:
    chtype attributes(Style s) const {
        chtype extra = A_NORMAL;
        if (s == Style::Header || s == Style::Accent || s == Style::Door || s == Style::Fault)
            extra = A_BOLD;
        if (color_) return COLOR_PAIR(static_cast<int>(s) + 1) | extra;
        if (s == Style::Title || s == Style::Selected) return A_REVERSE;
        if (s == Style::Warn || s == Style::Fault) return A_BOLD | A_UNDERLINE;
        if (s == Style::Dim) return A_DIM;
        return extra;
    }

    bool color_ = false;
    bool started_ = false;
};

struct Settings {
    std::uint64_t seed = 1;
    int speedIndex = 2;
    bool color = true;
    std::string savePath;
};

struct MenuItem {
    std::function<std::string()> label;
    std::function<void(int)> change;  // -1 / +1 with the left and right keys
};

// Generic vertical menu. Returns the chosen index, or -1 for Q.
int menu(Terminal& term, const std::string& title, const std::vector<MenuItem>& items,
         const std::function<std::vector<std::string>()>& notes, int selected = 0) {
    const int count = static_cast<int>(items.size());
    while (true) {
        std::vector<std::string> labels;
        for (const MenuItem& item : items) labels.push_back(item.label());
        Canvas canvas = term.canvas();
        renderMenu(canvas, title, labels, selected, notes());
        term.show(canvas);
        const int key = term.read(200);
        if (key == kKeyUp) selected = (selected + count - 1) % count;
        if (key == kKeyDown) selected = (selected + 1) % count;
        if ((key == kKeyLeft || key == kKeyRight) && items[selected].change) {
            items[selected].change(key == kKeyLeft ? -1 : 1);
        }
        if (key == kKeyEnter) return selected;
        if (key >= '1' && key <= '9' && key - '1' < count) return key - '1';
        if (key == 'q' || key == 'Q') return -1;
    }
}

MenuItem plain(const std::string& text) {
    return {[text]() { return text; }, nullptr};
}

void textScreen(Terminal& term, const std::string& title, const std::vector<std::string>& lines) {
    int first = 0;
    while (true) {
        Canvas canvas = term.canvas();
        renderText(canvas, title, lines, first, "UP/DOWN scroll   Q or ENTER back");
        term.show(canvas);
        const int key = term.read(200);
        if (key == kKeyUp && first > 0) --first;
        if (key == kKeyDown && first + 1 < static_cast<int>(lines.size())) ++first;
        if (key == 'q' || key == 'Q' || key == kKeyEnter) return;
    }
}

void play(Terminal& term, Session& session) {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    while (true) {
        int key = term.read(20);
        while (key != kNoKey) {
            if (!session.handleKey(key)) return;
            key = term.read(0);
        }
        const auto now = Clock::now();
        session.advance(std::chrono::duration<double>(now - last).count());
        last = now;
        Canvas canvas = term.canvas();
        renderSimulation(canvas, session.simulation(), session.view());
        term.show(canvas);
    }
}

void startSession(Terminal& term, const Settings& settings, const SimulationConfig& config,
                  SessionMode mode) {
    Session session(std::make_unique<Simulation>(config), mode, settings.savePath,
                    settings.speedIndex);
    play(term, session);
}

bool loadAndPlay(Terminal& term, const Settings& settings, const std::string& path) {
    std::string error;
    auto sim = loadSimulationFile(path, error);
    if (!sim) {
        textScreen(term, "LOAD SIMULATION", {"Could not load " + path, error});
        return false;
    }
    const auto deviations = teacherDeviations(sim->config());
    const SessionMode mode = deviations.empty() ? SessionMode::Classic : SessionMode::Advanced;
    Session session(std::move(sim), mode, settings.savePath, settings.speedIndex);
    session.handleKey(' ');  // start paused
    play(term, session);
    return true;
}

void advancedMenu(Terminal& term, const Settings& settings) {
    int algorithm = static_cast<int>(AlgorithmId::Cost);
    int scenario = static_cast<int>(ScenarioId::Normal);
    const int scenarios = kScenarioCount - 1;  // Custom lives in Sandbox
    const std::vector<MenuItem> items = {
        {[&]() {
             return std::string("Algorithm : < ") +
                    algorithmName(static_cast<AlgorithmId>(algorithm)) + " >";
         },
         [&](int d) { algorithm = (algorithm + d + kAlgorithmCount) % kAlgorithmCount; }},
        {[&]() {
             return std::string("Scenario  : < ") +
                    scenarioName(static_cast<ScenarioId>(scenario)) + " >";
         },
         [&](int d) { scenario = (scenario + d + scenarios) % scenarios; }},
        plain("Start"),
        plain("Back"),
    };
    int selected = 2;
    while (true) {
        selected = menu(term, "ADVANCED MODE", items, []() {
            return std::vector<std::string>{"LEFT/RIGHT change   ENTER select   Q back"};
        }, selected);
        if (selected < 0 || selected == 3) return;
        if (selected == 2) {
            startSession(term, settings,
                         scenarioConfig(static_cast<ScenarioId>(scenario),
                                        static_cast<AlgorithmId>(algorithm), settings.seed),
                         SessionMode::Advanced);
            return;
        }
    }
}

void sandboxMenu(Terminal& term, const Settings& settings) {
    SimulationConfig config = classicConfig(settings.seed);
    config.scenario = ScenarioId::Custom;

    struct Field {
        const char* key;
        int step;
    };
    std::vector<Field> fields = {
        {"elevators", 1},     {"capacity", 1},        {"ticksPerFloor", 1},
        {"populationCap", 10}, {"arrivalsMin", 1},    {"arrivalsMax", 1},
        {"arrivalPercent", 10}, {"minDoorTicks", 1},  {"doorTenthsPerPerson", 1},
        {"stayMin", 5},       {"stayMax", 5},         {"returnPercent", 5},
        {"failurePerMille", 1}, {"failureDuration", 50},
    };
    static const char* const weightKeys[] = {"weight2F", "weight3F", "weight4F", "weight5F",
                                             "weight6F", "weight7F", "weight8F", "weight9F",
                                             "weightAF", "weightBF", "weightCF"};
    for (const char* key : weightKeys) fields.push_back({key, 1});

    std::vector<MenuItem> items = {
        plain("Start sandbox"),
        {[&]() { return std::string("algorithm : < ") + algorithmName(config.algorithm) + " >"; },
         [&](int d) {
             config.algorithm = static_cast<AlgorithmId>(
                 (static_cast<int>(config.algorithm) + d + kAlgorithmCount) % kAlgorithmCount);
         }},
    };
    for (const Field field : fields) {
        items.push_back(
            {[&config, field]() {
                 return std::string(field.key) + " : < " + getConfigValue(config, field.key) + " >";
             },
             [&config, field](int d) {
                 SimulationConfig changed = config;
                 const int value = std::stoi(getConfigValue(config, field.key)) + d * field.step;
                 setConfigValue(changed, field.key, std::to_string(value));
                 if (validateConfig(changed).empty()) config = changed;  // else keep old value
             }});
    }
    items.push_back(plain("Back"));

    const auto notes = [&]() {
        const auto deviations = teacherDeviations(config);
        return std::vector<std::string>{
            "Settings that differ from the assignment: " + std::to_string(deviations.size()),
            "LEFT/RIGHT change   ENTER on Start / Back   Q back"};
    };
    int selected = 0;
    while (true) {
        selected = menu(term, "SANDBOX MODE", items, notes, selected);
        if (selected < 0 || selected == static_cast<int>(items.size()) - 1) return;
        if (selected == 0) {
            startSession(term, settings, config, SessionMode::Sandbox);
            return;
        }
    }
}

void benchmarkMenu(Terminal& term, const Settings& settings) {
    int scenario = 0;
    int runs = 5;
    int ticks = 3000;
    const std::vector<MenuItem> items = {
        {[&]() {
             return std::string("Scenario            : < ") +
                    scenarioName(static_cast<ScenarioId>(scenario)) + " >";
         },
         [&](int d) { scenario = (scenario + d + kScenarioCount - 1) % (kScenarioCount - 1); }},
        {[&]() { return "Seeds per algorithm : < " + std::to_string(runs) + " >"; },
         [&](int d) { runs = std::max(1, std::min(30, runs + d)); }},
        {[&]() { return "Ticks per run       : < " + std::to_string(ticks) + " >"; },
         [&](int d) { ticks = std::max(500, std::min(20000, ticks + d * 500)); }},
        plain("Run all algorithms"),
        plain("Back"),
    };
    int selected = 3;
    while (true) {
        selected = menu(term, "ALGORITHM BENCHMARK", items, []() {
            return std::vector<std::string>{
                "Same external demand for every algorithm. Full protocol: elevate_cli bench"};
        }, selected);
        if (selected < 0 || selected == 4) return;
        if (selected != 3) continue;

        BenchmarkSpec spec;
        for (int a = 0; a < kAlgorithmCount; ++a) {
            spec.algorithms.push_back(static_cast<AlgorithmId>(a));
        }
        spec.scenarios = {static_cast<ScenarioId>(scenario)};
        spec.firstSeed = settings.seed;
        spec.runs = runs;
        spec.ticks = ticks;

        Canvas canvas = term.canvas();
        renderText(canvas, "ALGORITHM BENCHMARK", {"running..."}, 0, "please wait");
        term.show(canvas);
        const auto results = runBenchmark(spec);

        std::vector<std::string> lines = {
            std::string(scenarioName(spec.scenarios[0])) + ", " + std::to_string(runs) +
                " seeds x " + std::to_string(ticks) + " ticks (means)",
            "",
            "algorithm          avgWait avgWait*   P95    Max  trips   usage  CV",
        };
        // Results come in blocks of `runs` seeds, one block per algorithm variant.
        for (std::size_t first = 0; first + runs <= results.size(); first += runs) {
            double sums[7] = {};
            for (int run = 0; run < runs; ++run) {
                const Metrics& m = results[first + run].metrics;
                const double values[7] = {m.meanWait,
                                          m.meanWaitWithPending,
                                          m.p95Wait,
                                          m.maxWait,
                                          static_cast<double>(m.completedTrips),
                                          static_cast<double>(m.totalUsage),
                                          m.usageImbalance};
                for (int i = 0; i < 7; ++i) sums[i] += values[i] / runs;
            }
            const RunResult& block = results[first];
            const char* name = algorithmName(block.algorithm);
            if (block.algorithm == AlgorithmId::Teacher) {
                name = block.lobbyRule == LobbyBoardingRule::DesignatedOnly ? "Teacher desig_only"
                                                                            : "Teacher or_unload";
            }
            char row[160];
            std::snprintf(row, sizeof row, "%-18s %7.1f %8.1f %6.0f %6.0f %6.0f %7.0f %.3f",
                          name, sums[0], sums[1], sums[2],
                          sums[3], sums[4], sums[5], sums[6]);
            lines.push_back(row);
        }
        lines.push_back("");
        lines.push_back("avgWait* includes people still waiting at the end.");
        std::ofstream out("elevate_benchmark_runs.csv", std::ios::trunc);
        if (out) {
            writeRunsCsv(out, spec, results);
            lines.push_back("Per run data written to elevate_benchmark_runs.csv");
        }
        textScreen(term, "BENCHMARK RESULTS", lines);
    }
}

void settingsMenu(Terminal& term, Settings& settings) {
    const std::vector<MenuItem> items = {
        {[&]() { return "Random seed   : < " + std::to_string(settings.seed) + " >"; },
         [&](int d) {
             if (d > 0 || settings.seed > 0) settings.seed += static_cast<std::uint64_t>(d);
         }},
        {[&]() {
             return "Start speed   : < " + std::to_string(Session::speed(settings.speedIndex)) +
                    " ticks/s >";
         },
         [&](int d) {
             settings.speedIndex =
                 std::max(0, std::min(Session::kSpeedCount - 1, settings.speedIndex + d));
         }},
        {[&]() { return std::string("Color         : < ") + (settings.color ? "on" : "off") + " >"; },
         [&](int) {
             settings.color = !settings.color;
             term.useColor(settings.color);
         }},
        plain("Back"),
    };
    int selected = 0;
    while (true) {
        selected = menu(term, "SETTINGS", items, [&]() {
            return std::vector<std::string>{"Save file: " + settings.savePath,
                                            "LEFT/RIGHT change   Q back"};
        }, selected);
        if (selected < 0 || selected == 3) return;
    }
}

void mainMenu(Terminal& term, Settings& settings) {
    const std::vector<MenuItem> items = {
        plain("1  Classic Mode        (assignment rules)"),
        plain("2  Advanced Mode       (algorithms, scenarios, failures)"),
        plain("3  Algorithm Benchmark"),
        plain("4  Sandbox Mode        (change any parameter)"),
        plain("5  Load Simulation"),
        plain("6  Settings"),
        plain("7  Help"),
        plain("8  Exit"),
    };
    int selected = 0;
    while (true) {
        const int choice = menu(term, "ELEVATE - Intelligent Elevator Dispatch System", items,
                                [&]() {
                                    return std::vector<std::string>{
                                        "12 floors, 3 elevators, capacity 10, up to 150 people",
                                        "seed " + std::to_string(settings.seed) +
                                            "   UP/DOWN + ENTER or number   Q quit"};
                                },
                                selected);
        if (choice < 0 || choice == 7) return;
        selected = choice;
        switch (choice) {
            case 0:
                startSession(term, settings, classicConfig(settings.seed), SessionMode::Classic);
                break;
            case 1: advancedMenu(term, settings); break;
            case 2: benchmarkMenu(term, settings); break;
            case 3: sandboxMenu(term, settings); break;
            case 4: loadAndPlay(term, settings, settings.savePath); break;
            case 5: settingsMenu(term, settings); break;
            case 6: textScreen(term, "HELP", helpLines()); break;
            default: break;
        }
    }
}

// Scripted run against the real curses library: draws every page, reads the
// screen back and reports what was found. Used to verify a build on a terminal.
int smokeTest(const AppOptions& options) {
    std::ostringstream report;
    bool ok = true;
    {
        Terminal term(options.color);
        Session session(std::make_unique<Simulation>(
                            scenarioConfig(ScenarioId::Normal, AlgorithmId::Teacher, options.seed)),
                        SessionMode::Advanced, options.savePath);
        report << "terminal " << term.width() << "x" << term.height() << "\n";
        auto frame = [&](const char* name, const std::string& expected) {
            Canvas canvas = term.canvas();
            renderSimulation(canvas, session.simulation(), session.view());
            term.show(canvas);
            std::string screen;
            std::vector<char> line(static_cast<std::size_t>(term.width()) + 1, 0);
            for (int y = 0; y < term.height(); ++y) {
                mvinnstr(y, 0, line.data(), term.width());
                screen += line.data();
                screen += '\n';
            }
            const bool found = screen.find(expected) != std::string::npos;
            ok = ok && found;
            report << name << (found ? " ok" : " MISSING '" + expected + "'") << "\n";
        };
        for (int i = 0; i < 120; ++i) session.handleKey('n');
        const bool small = term.width() < kMinWidth || term.height() < kMinHeight;
        frame("building", small ? "T" : "WAITING (destinations)");
        session.handleKey('3');
        session.handleKey('-');
        session.handleKey('r');
        session.handleKey('m');
        session.handleKey('f');
        session.handleKey('e');
        session.handleKey('2');
        session.handleKey('n');
        frame("after-keys", small ? "T" : "ADVANCED");
        session.handleKey('\t');
        frame("statistics", small ? "T" : "LIVE STATISTICS");
        session.handleKey('\t');
        frame("inspect", small ? "T" : "PASSENGER");
        session.handleKey('h');
        frame("help", "SIMULATION KEYS");
        report << "ticks " << session.simulation().tick() << "\n";
    }
    report << (ok ? "SMOKE PASS" : "SMOKE FAIL") << "\n";
    std::ofstream out(options.smokeReport, std::ios::trunc);
    out << report.str();
    return ok && out ? 0 : 1;
}

}  // namespace

int runApp(const AppOptions& options) {
    if (!options.smokeReport.empty()) return smokeTest(options);
    Settings settings;
    settings.seed = options.seed;
    settings.color = options.color;
    settings.savePath = options.savePath;
    Terminal term(options.color);
    if (!options.loadPath.empty()) {
        loadAndPlay(term, settings, options.loadPath);
    } else if (options.startClassic) {
        startSession(term, settings, classicConfig(settings.seed), SessionMode::Classic);
    }
    mainMenu(term, settings);
    return 0;
}

}  // namespace elevate::ui
